#!/usr/bin/env python3
"""Host-only music importer. Requires ffmpeg, ffprobe, mutagen; espeak-ng optional."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
from mutagen import File
from mutagen.oggopus import OggOpus

RATES={"hifi-plus":192,"hifi":160,"balanced":128,"compact":96,"ultra":64}
NATIVE={"mp3","flac","pcm_s16le","pcm_s16be","pcm_s24be","opus"}
LOSSLESS={"flac","alac","ape","wavpack","tta"}
MAX_TEXT=1024*1024

def run(args,**kw):
    return subprocess.run(args,check=True,**kw)

def probe(p):
    data=json.loads(run(["ffprobe","-v","error","-select_streams","a:0","-show_streams","-show_format","-of","json",str(p)],capture_output=True).stdout)
    s=data["streams"][0]
    if s["channels"] not in (1,2):
        raise ValueError("only mono/stereo sources; no automatic downmix")
    return s,data.get("format",{})

def lyrics(p):
    """Preserve ID3 descriptions/language and timed SYLT events in a sidecar."""
    obj=File(p)
    if obj is None or obj.tags is None:
        return []
    result=[]
    for key in obj.tags.keys():
        v=obj.tags[key]
        if getattr(v,"FrameID",None)=="USLT":
            result.append({"kind":"text","language":v.lang,"description":v.desc,"text":v.text})
        elif getattr(v,"FrameID",None)=="SYLT":
            result.append({"kind":"sylt","language":v.lang,"description":v.desc,"timestamp_format":v.format,"content_type":v.type,"events":[[t,int(ms)] for t,ms in v.text]})
        elif str(key).lower() in ("lyrics","unsyncedlyrics","syncedlyrics","\xa9lyr","wm/lyrics","wm/lyrics_synchronised"):
            values=v if isinstance(v,list) else [v]
            for item in values:
                raw=getattr(item,"value",item)
                if isinstance(raw,bytes):
                    result.append({"kind":"opaque_hex","field":str(key),"value":raw.hex()})
                else:
                    result.append({"kind":"text","field":str(key),"text":str(raw)})
    if len(json.dumps(result,ensure_ascii=False).encode())>MAX_TEXT:
        raise ValueError("lyrics exceed import metadata budget")
    return result

def digest(p):
    h=hashlib.sha256()
    with p.open("rb") as f:
        for chunk in iter(lambda:f.read(1024*1024),b""):h.update(chunk)
    return h.hexdigest()

def publish(src,dest):
    """Never overwrite an existing file. Source always remains untouched."""
    try:
        with dest.open("xb") as out:
            try:
                with src.open("rb") as inp:shutil.copyfileobj(inp,out)
                out.flush();os.fsync(out.fileno())
            except BaseException:
                out.close();dest.unlink();raise
    except FileExistsError:
        if digest(src)!=digest(dest):
            raise ValueError("destination exists with different content: "+dest.name)
        return False
    return True

def safe_stem(p):
    stem=re.sub(r'[<>:"/\\|?*\x00-\x1f]',"_",p.stem).strip(" .")
    if not stem or stem.upper().split(".")[0] in {"CON","PRN","AUX","NUL",*[f"COM{i}" for i in range(1,10)],*[f"LPT{i}" for i in range(1,10)]}:
        stem="track-"+digest(p)[:12]
    return stem[:100]

def import_track(source,root,mode,voice=False,language="en",allow_lossy=False):
    source=source.resolve(strict=True)
    root=root.resolve()
    s,fmt=probe(source)
    codec=s["codec_name"]; channels=s["channels"]
    # Do not transcode previously lossy music unless explicitly requested.
    lossless=codec in LOSSLESS or codec.startswith("pcm_")
    # Floating-point PCM cannot be proven lossless by an integer PCM hash.
    integer_lossless=lossless and not codec.startswith(("pcm_f","pcm_d")) and s.get("sample_fmt") not in ("flt","fltp","dbl","dblp")
    tags={**fmt.get("tags",{}),**s.get("tags",{})}
    lyrics_data=lyrics(source)
    sibling=source.with_suffix(".lrc")
    external=sibling.read_bytes() if sibling.is_file() else None
    if external is not None:
        if len(external)>MAX_TEXT:raise ValueError("LRC exceeds budget")
        external.decode("utf-8-sig")
    name=safe_stem(source)
    with tempfile.TemporaryDirectory() as td:
        temp=Path(td); selected=source; decision="preserve"
        if mode=="lossless" and integer_lossless and codec!="flac":
            target=temp/"track.flac"
            run(["ffmpeg","-nostdin","-v","error","-i",str(source),"-map","0:a:0","-map_metadata","0","-vn","-c:a","flac","-compression_level","8",str(target)])
            # FLAC supports only up to 24-bit in this encoder; compare original and output as s32le.
            hashes=[]
            for x in (source,target):
                hashes.append(run(["ffmpeg","-nostdin","-v","error","-i",str(x),"-map","0:a:0","-c:a","pcm_s32le","-f","hash","-hash","sha256","-"],capture_output=True).stdout)
            if hashes[0]!=hashes[1] or probe(target)[0]["sample_rate"]!=s["sample_rate"]:
                raise ValueError("lossless conversion verification failed")
            if target.stat().st_size<source.stat().st_size:selected=target;decision="flac"
        elif mode in RATES and (lossless or allow_lossy) and codec!="opus":
            target=temp/"track.opus"
            run(["ffmpeg","-nostdin","-v","error","-i",str(source),"-map","0:a:0","-map_metadata","-1","-vn","-c:a","libopus","-application","audio","-vbr","on","-b:a",f"{RATES[mode]}k",str(target)])
            o=OggOpus(target)
            text=[x["text"] for x in lyrics_data if x["kind"]=="text"]
            # The embedded player bounds OpusTags at 8192 bytes. Reserve
            # headroom for vendor string, packet framing and other fields.
            budget=6000
            for key,value in tags.items():
                if key.lower() not in ("title","artist","album","album_artist","track","disc","date","genre","replaygain_track_gain","replaygain_album_gain","replaygain_track_peak","replaygain_album_peak"):continue
                n=len(key.encode())+len(str(value).encode())+8
                if n<=budget:o[key]=[str(value)];budget-=n
            need=sum(len(t.encode())+12 for t in text)
            if text and need<=budget:o["LYRICS"]=text
            o.save(padding=lambda _:0)
            if probe(target)[0]["channels"]!=channels:raise ValueError("channel count changed")
            run(["ffmpeg","-nostdin","-v","error","-xerror","-i",str(target),"-f","null","-"])
            if target.stat().st_size<source.stat().st_size:selected=target;decision="opus"
        dest=root/"Music"/(name+selected.suffix.lower())
        if dest.resolve()==source:raise ValueError("source already at destination")
        # Sidecars contain only data not guaranteed to roundtrip in the new tag system.
        side=[]
        if selected!=source:
            embedded=lyrics(selected)
            if embedded!=lyrics_data and lyrics_data:
                if decision=="opus":
                    # Plain text in OpusTags; retain descriptions/language and timed/opaque fields separately.
                    stored=[x["text"] for x in embedded if x["kind"]=="text"]
                    side=[x for x in lyrics_data if x["kind"]!="text" or x.get("text") not in stored or x.get("language") or x.get("description") or x.get("field","").lower() not in ("","lyrics")]
                else:side=lyrics_data
        staged=[(selected,dest)]
        if side:
            p=temp/"lyrics.json";p.write_text(json.dumps(side,ensure_ascii=False,indent=2),encoding="utf-8")
            staged.append((p,dest.with_suffix(dest.suffix+".lyrics.json")))
        if external is not None:
            p=temp/"external.lrc";p.write_bytes(external);staged.append((p,dest.with_suffix(".lrc")))
        if voice:
            title=str(next((v for k,v in tags.items() if k.lower()=="title"),source.stem))[:250]
            if not re.fullmatch(r"[A-Za-z0-9_+-]{1,32}",language):raise ValueError("invalid voice language")
            wav=temp/"voice.wav";speech=temp/"voice.opus"
            run(["espeak-ng","-v",language,"-w",str(wav),"--stdin"],input=title.encode())
            run(["ffmpeg","-nostdin","-v","error","-i",str(wav),"-ac","1","-c:a","libopus","-application","voip","-b:a","16k","-vbr","on",str(speech)])
            staged.append((speech,root/"Voice"/(dest.name+".opus")))
        # Preflight every target, then exclusive writes; remove newly created files if a later write fails.
        for a,b in staged:
            if b.exists() and digest(a)!=digest(b):raise ValueError("destination collision: "+b.name)
        created=[]
        try:
            for a,b in staged:
                b.parent.mkdir(parents=True,exist_ok=True)
                if publish(a,b):created.append(b)
        except BaseException:
            for b in reversed(created):b.unlink()
            raise
        return {"file":dest.name,"decision":decision,"source_bytes":source.stat().st_size,
                "music_bytes":dest.stat().st_size,"extra_bytes":sum(b.stat().st_size for _,b in staged[1:]),
                "channels":channels,"source_codec":codec,"output_codec":probe(dest)[0]["codec_name"]}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("sources",nargs="+",type=Path)
    p.add_argument("--destination",required=True,type=Path)
    p.add_argument("--mode",choices=["preserve","lossless",*RATES],default="hifi")
    p.add_argument("--allow-lossy-transcode",action="store_true")
    p.add_argument("--voice",action="store_true")
    p.add_argument("--language",default="en")
    a=p.parse_args()
    for src in a.sources:
        print(json.dumps(import_track(src,a.destination,a.mode,a.voice,a.language,a.allow_lossy_transcode),ensure_ascii=False))
if __name__=="__main__":main()
