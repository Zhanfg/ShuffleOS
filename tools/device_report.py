#!/usr/bin/env python3
"""Linux read-only device geometry report. No serials, file names or endpoint writes."""
import argparse
import json
from pathlib import Path

PIDS={"1303":"normal","1233":"dfu"}

def number(path):
    try:
        v=int(path.read_text().strip())
        return v if v>=0 else None
    except (OSError,ValueError):
        return None

def collect(usb,blocks):
    result=[]
    for path in sorted(usb.iterdir()):
        try:
            vid=(path/"idVendor").read_text().strip().lower()
            pid=(path/"idProduct").read_text().strip().lower()
        except OSError:
            continue
        if vid!="05ac" or pid not in PIDS:
            continue
        item={"vid":vid,"pid":pid,"mode":PIDS[pid],"firmware_family":None,"block_devices":[]}
        parent=path.resolve()
        for b in sorted(blocks.iterdir()):
            try:
                resolved=b.resolve(strict=True)
            except OSError:
                continue
            if parent not in resolved.parents:
                continue
            sectors=number(b/"size")
            logical=number(b/"queue/logical_block_size")
            physical=number(b/"queue/physical_block_size")
            part=number(b/"partition")
            item["block_devices"].append({"partition":part,"start_sector_512":number(b/"start"),
                "sectors_512":sectors,"bytes":sectors*512 if sectors is not None else None,
                "logical_block_size":logical,"physical_block_size":physical,
                "read_only":number(b/"ro")})
        result.append(item)
    return {"devices":result,"note":"Sysfs metadata only; no serial numbers, filenames, raw sectors or firmware-family inference."}

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--usb",type=Path,default=Path("/sys/bus/usb/devices"))
    p.add_argument("--blocks",type=Path,default=Path("/sys/class/block"))
    args=p.parse_args()
    report=collect(args.usb,args.blocks)
    print(json.dumps(report,indent=2))
    raise SystemExit(0 if report["devices"] else 2)
