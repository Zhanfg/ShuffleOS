"""Read-only MSE directory observations, not a flash layout or image validator."""
import hashlib
import plistlib
import struct
import zipfile

def observations(data):
    # Record only offsets of known short format markers, not binary content.
    markers = (b"]ih[", b"!ATA", b"DNAN", b"8443", b"844A", b"osos", b"soso", b"2.0")
    result = {}
    for marker in markers:
        positions = []
        start = 0
        while len(positions) < 12:
            at = data.find(marker, start)
            if at < 0:
                break
            positions.append(at)
            start = at + len(marker)
        if positions:
            result[marker.decode("ascii")] = positions
    return result

def key_structure(value, depth=0):
    if depth >= 4:
        return type(value).__name__
    if isinstance(value, dict):
        return {str(k): key_structure(v, depth+1) for k,v in sorted(value.items())[:64]}
    if isinstance(value, list):
        return [key_structure(v, depth+1) for v in value[:8]]
    return type(value).__name__

def mse_directory(data):
    if len(data) < 0x10c or data[0x100:0x104] != b"]ih[":
        return {"status": "unknown_header", "sections": [], "marker_offsets": observations(data)}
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
        result["members"].append({"name": name, "sha256": hashlib.sha256(payload).hexdigest(), "marker_offsets": observations(payload) if not name.endswith(".plist") else {}})
        if name == "Firmware.MSE":
            result["mse"] = mse_directory(payload)
        if name in ("manifest.plist", "Restore.plist"):
            parsed = plistlib.loads(payload)
            if not isinstance(parsed, dict):
                raise ValueError("unexpected manifest type")
            result[name + "_schema"] = key_structure(parsed)
            result[name] = {k: v for k, v in parsed.items() if k in (
                "FirmwareName", "BootloaderName", "BuildVersion", "ProductVersion",
                "UpdaterFamilyID", "FamilyID") and isinstance(v, (str,int))}
    return result
