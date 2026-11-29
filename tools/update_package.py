#!/usr/bin/env python3
"""Offline verification only. No device access and no installer."""
import argparse
import hashlib
import json
import re
import subprocess
import tempfile
from pathlib import Path

MAX_PAYLOAD=16*1024*1024
MAX_MANIFEST=4096
TARGET="shuffle-a1373-s5l8443"
VIRTUAL_TARGET="virtual-shuffle-qemu"

def unique(pairs):
    result={}
    for k,v in pairs:
        if k in result:raise ValueError("duplicate manifest key")
        result[k]=v
    return result

def verify(manifest:Path,signature:Path,payload:Path,public_key:Path,minimum_sequence:int, target:str=TARGET):
    if target not in (TARGET,VIRTUAL_TARGET):raise ValueError("unknown expected target")
    if manifest.stat().st_size>MAX_MANIFEST or signature.stat().st_size!=64:raise ValueError("invalid package size")
    raw=manifest.read_bytes()
    sig=signature.read_bytes()
    data=json.loads(raw,object_pairs_hook=unique)
    if not isinstance(data,dict) or set(data)!={"schema","target","channel","version","sequence","size","sha256"}:raise ValueError("invalid manifest fields")
    if type(data["schema"]) is not int or data["schema"]!=1 or data["target"]!=target or data["channel"] not in ("stable","beta","nightly"):raise ValueError("unsupported package")
    if not isinstance(data["version"],str) or not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+(?:-[a-z0-9.-]+)?",data["version"]):raise ValueError("invalid version")
    if type(data["sequence"]) is not int or not minimum_sequence<data["sequence"]<=2**63-1:raise ValueError("rollback or invalid sequence")
    if type(data["size"]) is not int or not 0<data["size"]<=MAX_PAYLOAD:raise ValueError("invalid payload size")
    if not isinstance(data["sha256"],str) or not re.fullmatch(r"[0-9a-f]{64}",data["sha256"]):raise ValueError("invalid hash")
    # Authenticate precisely the bytes parsed above using a separately trusted Ed25519 public key.
    with tempfile.TemporaryDirectory() as td:
        m=Path(td)/"manifest";s=Path(td)/"signature"
        m.write_bytes(raw);s.write_bytes(sig)
        r=subprocess.run(["openssl","pkeyutl","-verify","-pubin","-inkey",str(public_key),"-rawin","-in",str(m),"-sigfile",str(s)],capture_output=True,timeout=10)
        if r.returncode:raise ValueError("signature verification failed")
    h=hashlib.sha256();count=0
    with payload.open("rb") as f:
        for chunk in iter(lambda:f.read(65536),b""):
            count+=len(chunk)
            if count>data["size"]:raise ValueError("payload too large")
            h.update(chunk)
    if count!=data["size"] or h.hexdigest()!=data["sha256"]:raise ValueError("payload verification failed")
    return {"verified":True,"manifest":data,"install_allowed":False,"reason":"physical boot and recovery gate not satisfied"}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for k in ("manifest","signature","payload","public_key"):p.add_argument(k,type=Path)
    p.add_argument("--minimum-sequence",type=int,required=True)
    p.add_argument("--target",choices=[TARGET,VIRTUAL_TARGET],default=TARGET)
    a=p.parse_args()
    if a.minimum_sequence<0:p.error("minimum sequence must be nonnegative")
    try:print(json.dumps(verify(a.manifest,a.signature,a.payload,a.public_key,a.minimum_sequence,a.target),indent=2))
    except (ValueError,OSError,subprocess.SubprocessError) as e:p.exit(1,str(e)+"\n")
if __name__=="__main__":main()
