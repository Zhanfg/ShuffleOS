import subprocess
import tempfile
import unittest
from pathlib import Path
from mutagen.flac import FLAC
from mutagen.oggopus import OggOpus
from mutagen.id3 import ID3,USLT,SYLT
from tools.smart_import import import_track,probe,digest

class SmartImport(unittest.TestCase):
    def test_import(self):
        with tempfile.TemporaryDirectory() as td:
            root=Path(td); src=root/"Track.flac"; dest=root/"out"
            subprocess.run(["ffmpeg","-v","error","-f","lavfi","-i","anoisesrc=color=pink:amplitude=0.1:sample_rate=44100:duration=4:seed=42","-ac","2","-c:a","flac",str(src)],check=True)
            f=FLAC(src);f["TITLE"]="Synthetic song";f["LYRICS"]="[00:01.00]Synthetic lyrics";f.save()
            src.with_suffix(".lrc").write_text("[00:01.00]External lyrics",encoding="utf-8")
            h=digest(src)
            r=import_track(src,dest,"hifi",True)
            self.assertEqual(r["decision"],"opus")
            self.assertEqual(r["channels"],2)
            self.assertLess(r["music_bytes"],r["source_bytes"])
            o=dest/"Music"/r["file"]
            self.assertEqual(OggOpus(o)["lyrics"],["[00:01.00]Synthetic lyrics"])
            self.assertEqual(probe(o)[0]["channels"],2)
            voice=dest/"Voice"/(o.name+".opus")
            self.assertEqual(probe(voice)[0]["channels"],1)
            self.assertEqual(digest(src),h)
            self.assertTrue(o.with_suffix(".lrc").exists())
            with self.assertRaises(ValueError):import_track(src,dest,"ultra",False)
            print("SmartImport stereo compression, lyrics, mono voice and source preservation:",r)
    def test_lossless(self):
        with tempfile.TemporaryDirectory() as td:
            root=Path(td);src=root/"Track.wav"
            subprocess.run(["ffmpeg","-v","error","-f","lavfi","-i","sine=duration=2","-ac","2","-c:a","pcm_s16le",str(src)],check=True)
            r=import_track(src,root/"out","lossless")
            self.assertEqual(r["decision"],"flac")
            self.assertEqual(r["channels"],2)
            self.assertLess(r["music_bytes"],r["source_bytes"])
    def test_lossy_preserve(self):
        with tempfile.TemporaryDirectory() as td:
            root=Path(td);src=root/"Song.mp3"
            subprocess.run(["ffmpeg","-v","error","-f","lavfi","-i","sine=duration=1","-ac","2","-c:a","libmp3lame",str(src)],check=True)
            tags=ID3(src);tags.add(USLT(encoding=3,lang="eng",desc="",text="plain"));tags.add(SYLT(encoding=3,lang="eng",format=2,type=1,desc="",text=[("word",500)]));tags.save(src)
            r=import_track(src,root/"out","hifi")
            self.assertEqual(r["decision"],"preserve")
            self.assertEqual(digest(src),digest(root/"out"/"Music"/"Song.mp3"))
