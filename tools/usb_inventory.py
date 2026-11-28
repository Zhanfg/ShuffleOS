#!/usr/bin/env python3
"""Read-only Linux USB sysfs inventory. Does not open USB device endpoints."""
import argparse
import json
from pathlib import Path

MODES = {0x1303: "normal", 0x1233: "dfu"}

def scan(root):
    devices = []
    for path in sorted(root.iterdir()):
        try:
            vendor = int((path / "idVendor").read_text().strip(), 16)
            product = int((path / "idProduct").read_text().strip(), 16)
        except (OSError, ValueError):
            continue
        if vendor != 0x05ac or product not in MODES:
            continue
        try:
            revision = (path / "bcdDevice").read_text().strip()
            if len(revision) > 8 or any(c not in "0123456789abcdefABCDEF." for c in revision):
                revision = None
        except OSError:
            revision = None
        devices.append({"vid": "05ac", "pid": f"{product:04x}", "mode": MODES[product],
                        "usb_revision": revision, "firmware_family": None})
    return devices

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--sysfs", type=Path, default=Path("/sys/bus/usb/devices"))
    a = p.parse_args()
    devices = scan(a.sysfs)
    print(json.dumps({"devices": devices, "note": "USB revision is not proof of firmware family; no serials collected."}, indent=2))
    return 0 if devices else 2

if __name__ == "__main__":
    raise SystemExit(main())
