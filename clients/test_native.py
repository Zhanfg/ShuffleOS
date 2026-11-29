"""CI smoke tests. The application itself never launches a codec process."""
import hashlib
import math
import pathlib
import random
import struct
import subprocess
import sys
import tempfile
import wave
exe=pathlib.Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as td:
    root=pathlib.Path(td)
    src=root/"stereo.wav"; random.seed(42)
    with wave.open(str(src),"wb") as w:
        w.setparams((2,2,44100,0,"NONE","not compressed"))
        data=bytearray()
        for i in range(44100*3):
            data.extend(struct.pack("<hh",int(7000*math.sin(i*.1)+random.randint(-1000,1000)),int(5000*math.sin(i*.07))))
        w.writeframes(data)
    before=hashlib.sha256(src.read_bytes()).digest()
    dest=root/"output";dest.mkdir()
    subprocess.run([str(exe),str(src),str(dest),"160","0"],check=True)
    out=dest/"Music"/"stereo.opus"
    assert out.is_file() and out.stat().st_size<src.stat().st_size
    b=out.read_bytes();at=b.index(b"OpusHead");assert b[at+9]==2
    assert hashlib.sha256(src.read_bytes()).digest()==before
    h=hashlib.sha256(b).digest()
    assert subprocess.run([str(exe),str(src),str(dest),"160","0"]).returncode!=0
    assert hashlib.sha256(out.read_bytes()).digest()==h
    dest2=root/"preserve";dest2.mkdir()
    subprocess.run([str(exe),str(src),str(dest2),"0","0"],check=True)
    assert (dest2/"Music"/src.name).read_bytes()==src.read_bytes()
    preview=exe.with_name("preview-test"+exe.suffix)
    subprocess.run([str(preview),str(src)],check=True)
    subprocess.run([str(preview),str(out)],check=True)
    print("Embedded native codec: stereo, compression, original preservation, collision protection PASS",src.stat().st_size,out.stat().st_size)
