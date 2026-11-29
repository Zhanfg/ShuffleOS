#!/usr/bin/env python3
"""Create an explicitly non-flashable virtual image envelope."""
import argparse
import struct
import zlib
from pathlib import Path

def pack(payload:bytes,sequence:int):
    if not 0<len(payload)<=16*1024*1024 or not 0<sequence<2**64:
        raise ValueError("invalid virtual image")
    return struct.pack("<8sIQI8s",b"SHUFVRT1",len(payload),sequence,zlib.crc32(payload),bytes(8))+payload
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source",type=Path);p.add_argument("output",type=Path);p.add_argument("--sequence",type=int,required=True)
    a=p.parse_args()
    if a.source.stat().st_size>16*1024*1024:p.error("payload too large")
    result=pack(a.source.read_bytes(),a.sequence)
    with a.output.open("xb") as f:f.write(result)
if __name__=="__main__":main()
