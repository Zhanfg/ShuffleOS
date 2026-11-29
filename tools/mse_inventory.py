"""Read-only MSE directory observations, not a flash layout or image validator."""
import hashlib
import plistlib
import struct
import zipfile

def mse_directory(data):
    if len(data) < 0x10c or data[0x100:0x104] != b"]ih[":
        return {"status": "unknown_header", "sections": []}
    offset = struct.unpack_from("<I", data, 0x104)[0]
    if offset < 0x10c or offset > len(data) - 40:
        raise ValueError("MSE directory offset out of range")
    sections = []
    # On these formats directory records are 40 bytes; target/name are reversed FourCCs.
    # Report raw offsets rather than inferring physical addresses or payload boundaries.
    for i in range(128):
        at = offset + i * 40
        if at > len(data) - 40:
            raise ValueError("MSE directory truncated")
        target, name, used, pos, length, *rest = struct.unpack_from("<4s4s8I", data, at)
        if target not in (b"!ATA", b"DNAN"):
            if not sections:
                return {"status": "unknown_directory", "directory_offset": offset, "sections": []}
            return {"status": "recognized_records", "directory_offset": offset, "sections": sections}
        if not all(32 <= c < 127 for c in name):
            raise ValueError("invalid section name")
        if pos > len(data) or length > len(data):
            raise ValueError("MSE record exceeds archive length")
        sections.append({"target": target[::-1].decode("ascii"), "name": name[::-1].decode("ascii"),
                         "record_offset": at, "stored_offset": pos, "stored_length": length})
    raise ValueError("MSE directory record limit exceeded")

def details(archive):
    members = archive.namelist()
    result = {"members": []}
    for name in members:
        payload = archive.read(name)
        result["members"].append({"name": name, "sha256": hashlib.sha256(payload).hexdigest()})
        if name == "Firmware.MSE":
            result["mse"] = mse_directory(payload)
        if name in ("manifest.plist", "Restore.plist"):
            parsed = plistlib.loads(payload)
            if not isinstance(parsed, dict):
                raise ValueError("unexpected manifest type")
            result[name] = {k: v for k, v in parsed.items() if k in (
                "FirmwareName", "BootloaderName", "BuildVersion", "ProductVersion",
                "UpdaterFamilyID", "FamilyID") and isinstance(v, (str,int))}
    return result
