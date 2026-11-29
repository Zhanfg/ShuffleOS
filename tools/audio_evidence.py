"""Read-only audio-section fingerprints; never exports firmware bytes."""
import hashlib
import math
from collections import Counter

NAMES=("mp3d","aacl","acel","alac","audi")
MARKERS=(b"\x7fELF",b"84432.0",b"RIFF",b"OggS",b"fLaC",b"SM1",b"sm1",b"ID3")

def entropy(data):
    n=len(data)
    return round(-sum((v/n)*math.log2(v/n) for v in Counter(data).values()),4) if n else 0

def profile(data,sections):
    result={}
    for s in sections:
        name=s.get("name")
        if name not in NAMES:
            continue
        if name in result:
            raise ValueError("duplicate audio section")
        off,size=s["stored_offset"],s["stored_length"]
        if off<0 or size<=0 or off>len(data) or size>len(data)-off:
            raise ValueError("audio record outside container")
        part=data[off:off+size]
        windows=[entropy(part[i:i+4096]) for i in range(0,len(part),4096)]
        result[name]={"offset":off,"length":size,"sha256":hashlib.sha256(part).hexdigest(),
                      "entropy":entropy(part),"window_entropy_min":min(windows),
                      "window_entropy_max":max(windows),"zero_bytes":part.count(0),
                      "ff_bytes":part.count(255),
                      "marker_counts":{m.hex():part.count(m) for m in MARKERS},
                      "classification":"unverified"}
    return result
