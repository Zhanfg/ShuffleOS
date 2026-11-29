import argparse
import json
from pathlib import Path

def compare(reports):
    groups={}
    for r in reports:
        for name,entry in r["details"]["mse"]["audio_evidence"].items():
            groups.setdefault(name,[]).append({"file":r["file"],**entry})
    return {name:{"same_hash":len({e["sha256"] for e in entries})==1,
                  "entries":entries} for name,entries in sorted(groups.items())}

if __name__=="__main__":
    p=argparse.ArgumentParser()
    p.add_argument("directory",type=Path)
    a=p.parse_args()
    reports=[json.loads(x.read_text()) for x in sorted(a.directory.glob("*.json"))]
    if len(reports)!=3 or {r["file"].split(".")[0] for r in reports}!={"iPod_134","iPod_135","iPod_136"}:
        raise SystemExit("expected three distinct Shuffle family reports")
    result=compare(reports)
    if set(result)!={"mp3d","aacl","acel","alac","audi"} or any(len(x["entries"])!=3 for x in result.values()):
        raise SystemExit("incomplete evidence")
    print(json.dumps(result,indent=2))
