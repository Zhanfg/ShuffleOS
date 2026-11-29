#!/usr/bin/env python3
"""Read-only catalog, verified IPSW inventory; never extracts or flashes."""
import argparse
import hashlib
import json
import pathlib
import urllib.request
import zipfile
try:
    from .mse_inventory import details
except ImportError:
    from mse_inventory import details

CATALOG = {
    "134": ("iPod_134.1.0.1.ipsw", "099f85ee4cbddc5a06355a875eeddb3a4cfa7e91", 1811475, "https://secure-appldnld.apple.com/iPod/SBML/osx/bundles/061-9471.20101102.NbU7y/"),
    "135": ("iPod_135.1.0.2.ipsw", "7bfb683fc487beb70e614bc26b5fe226dcc6dd33", 1813224, "https://secure-appldnld.apple.com/iPod/SBML/osx/bundles/041-6857.20121203.D0c4r/"),
    "136": ("iPod_136.1.0.3.ipsw", "68be9d254930c5cfa9833c8b5c450421785ff64e", 1813485, "https://secure-appldnld.apple.com/ipod/sbml/osx/bundles/031-17484-20150205-77E7B2BE-AC97-11E4-9C3C-8BC5C351B811/"),
    "recovery": ("x12330000_Recovery.ipsw", "5f75b2acd9b8cc2456cb35b703d77be4be4ba28b", 145481, "https://secure-appldnld.apple.com/ipod/sbml/osx/bundles/031-17484-20150205-77E7B2BE-AC97-11E4-9C3C-8BC5C351B811/"),
}

def inspect(path, entry):
    name, expected, size, _ = entry
    with open(path, "rb") as f:
        data = f.read(size + 1)
    if len(data) != size or hashlib.sha1(data).hexdigest() != expected:
        raise ValueError("firmware length or published SHA-1 mismatch")
    import io
    with zipfile.ZipFile(io.BytesIO(data)) as archive:
        members = archive.infolist()
        if len(members) > 128 or sum(m.file_size for m in members) > 32 * 1024 * 1024:
            raise ValueError("archive exceeds inspection limits")
        if len({m.filename for m in members}) != len(members):
            raise ValueError("duplicate archive entries")
        if archive.testzip() is not None:
            raise ValueError("archive CRC failure")
        return {"file": name, "sha1": expected, "sha256": hashlib.sha256(data).hexdigest(),
                "size": size, "members": [{"name": m.filename, "size": m.file_size}
                for m in members], "verified_against_public_catalog": True, "details": details(archive)}

def download(entry, directory):
    name, _, size, base = entry
    dest = directory / name
    if dest.exists():
        return dest
    with urllib.request.urlopen(base + name, timeout=30) as response:
        data = response.read(size + 1)
    if len(data) != size or hashlib.sha1(data).hexdigest() != entry[1]:
        raise ValueError("download length or SHA-1 mismatch")
    with dest.open("xb") as f:
        f.write(data)
    return dest

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("family", choices=CATALOG)
    group = p.add_mutually_exclusive_group(required=True)
    group.add_argument("--file", type=pathlib.Path)
    group.add_argument("--download-to", type=pathlib.Path)
    args = p.parse_args()
    entry = CATALOG[args.family]
    if args.download_to:
        args.download_to.mkdir(parents=True, exist_ok=True)
    path = args.file or download(entry, args.download_to)
    print(json.dumps(inspect(path, entry), indent=2))

if __name__ == "__main__":
    main()
