#!/usr/bin/env python3
"""Read-only Windows device geometry and SCSI VPD SysInfoExtended probe.

Sanitizes all serial numbers, FireWireGUIDs, volume serials, and PnP instance
serial segments by default so outputs are safe to share in issue reports or Git.
"""
import argparse
import ctypes
import json
import plistlib
import re
import subprocess
import sys

PIDS = {"1303": "normal", "1233": "dfu"}

ALLOWED_SYSINFO_KEYS = (
    "UpdaterFamilyID",
    "FamilyID",
    "BuildID",
    "VisibleBuildID",
    "BuildVersion",
    "FirmwareVersion",
    "HardwareVersion",
    "BoardID",
    "ChipID",
    "ProductType",
    "USBVersion",
    "MaxTransferSize",
    "SectorSize",
    "LogicalBlockSize",
    "BlockSize",
    "VoiceOverSupported",
    "Language",
    "FireWireVersions",
    "OEMID",
    "OEMU",
    "OEMV",
    "AudioCodecs",
    "BinaryUpdateInformation",
    "PodcastsSupported",
    "AudioBookSupported",
    "VolumeLimitSupported",
    "SupportsVolumeLimit",
    "SupportsSoundCheck",
    "MinITunesVersion",
    "MinBuildID",
    "SoftwareBehavior",
    "FormatType",
    "VolumeFormat",
    "UpdateMethod",
    "ShadowDB",
    "ShadowDBVersion",
    "Speakable",
    "FWPartSize",
    "DefaultFWPartSize",
    "ReservedMB",
    "MaxTransferSpeed",
    "ConnectedBus",
    "MinVolumeLevel",
    "MaxVolumeLevel",
    "MinChargingCurrent",
    "PowerInformation",
    "AutoRebootAfterFirmwareUpdate",
    "BangFolder",
    "Crumbs",
)

SENSITIVE_KEY_SUBSTRINGS = ("serial", "guid", "udid", "ecid", "mac", "imei", "meid")

IOCTL_SCSI_PASS_THROUGH_DIRECT = 0x0004D014
SCSI_IOCTL_DATA_IN = 1
GENERIC_READ = 0x80000000
GENERIC_WRITE = 0x40000000
FILE_SHARE_READ = 0x00000001
FILE_SHARE_WRITE = 0x00000002
OPEN_EXISTING = 3


class _ScsiPassThroughDirect(ctypes.Structure):
    _fields_ = [
        ("Length", ctypes.c_ushort),
        ("ScsiStatus", ctypes.c_ubyte),
        ("PathId", ctypes.c_ubyte),
        ("TargetId", ctypes.c_ubyte),
        ("Lun", ctypes.c_ubyte),
        ("CdbLength", ctypes.c_ubyte),
        ("SenseInfoLength", ctypes.c_ubyte),
        ("DataIn", ctypes.c_ubyte),
        ("DataTransferLength", ctypes.c_uint32),
        ("TimeOutValue", ctypes.c_uint32),
        ("DataBuffer", ctypes.c_void_p),
        ("SenseInfoOffset", ctypes.c_uint32),
        ("Cdb", ctypes.c_ubyte * 16),
    ]


class _ScsiPassThroughDirectWithSense(ctypes.Structure):
    _fields_ = [
        ("sptd", _ScsiPassThroughDirect),
        ("Filler", ctypes.c_uint32),
        ("SenseBuf", ctypes.c_ubyte * 32),
    ]


def sanitize_instance_id(instance_id):
    """Strip the device-specific serial/instance suffix from a Windows PnP ID."""
    if not instance_id:
        return None
    parts = str(instance_id).split("\\")
    if len(parts) >= 3:
        return "\\".join(parts[:2] + ["<REDACTED>"])
    return str(instance_id)


def parse_vid_pid(instance_id):
    """Extract lowercase 4-hex-digit (vid, pid) from a Windows PnP InstanceId."""
    if not instance_id:
        return None, None
    m_vid = re.search(r"VID_([0-9A-Fa-f]{4})", instance_id)
    m_pid = re.search(r"PID_([0-9A-Fa-f]{4})", instance_id)
    vid = m_vid.group(1).lower() if m_vid else None
    pid = m_pid.group(1).lower() if m_pid else None
    return vid, pid


def key_schema(value, depth=0):
    """Return structural key types without leaking concrete private values."""
    if depth >= 4:
        return type(value).__name__
    if isinstance(value, dict):
        return {
            str(k): key_schema(v, depth + 1)
            for k, v in sorted(value.items())[:64]
            if not any(s in str(k).lower() for s in SENSITIVE_KEY_SUBSTRINGS)
        }
    if isinstance(value, list):
        return [key_schema(v, depth + 1) for v in value[:4]]
    return type(value).__name__


def _sanitize_value(value, depth=0):
    if depth >= 6:
        return None
    if isinstance(value, dict):
        out = {}
        for k, v in value.items():
            ks = str(k)
            if any(s in ks.lower() for s in SENSITIVE_KEY_SUBSTRINGS):
                continue
            sv = _sanitize_value(v, depth + 1)
            if sv is not None:
                out[ks] = sv
        return out
    if isinstance(value, list):
        items = [_sanitize_value(v, depth + 1) for v in value]
        return [x for x in items if x is not None]
    if isinstance(value, (str, int, bool, float)):
        return value
    if isinstance(value, bytes):
        return f"<bytes:{len(value)}>"
    return None


def sanitize_sysinfo(parsed):
    """Extract only allowlisted non-identifying hardware/firmware metadata."""
    if not isinstance(parsed, dict):
        return None
    safe = {}
    for k in ALLOWED_SYSINFO_KEYS:
        if k in parsed:
            sv = _sanitize_value(parsed[k])
            if sv is not None:
                safe[k] = sv
    return {
        "fields": safe,
        "schema": key_schema(parsed),
    }


def parse_standard_inquiry(raw):
    """Decode standard 36+ byte SCSI INQUIRY (EVPD=0) payload."""
    if len(raw) < 36:
        return None
    return {
        "peripheral_type": raw[0] & 0x1F,
        "removable": bool(raw[1] & 0x80),
        "spc_version": raw[2],
        "vendor": raw[8:16].decode("ascii", "replace").strip(),
        "product": raw[16:32].decode("ascii", "replace").strip(),
        "revision": raw[32:36].decode("ascii", "replace").strip(),
    }


def parse_vpd_supported_pages(raw):
    """Decode SCSI VPD page 0x00 / 0xC0 supported page list."""
    if len(raw) < 4:
        return []
    length = raw[3]
    pages = list(raw[4 : 4 + length])
    return pages


def parse_vpd_page_chunk(raw):
    """Extract payload bytes from a single Apple VPD XML page response."""
    if len(raw) < 4:
        return b""
    length = raw[3]
    return bytes(raw[4 : 4 + length])


def parse_sysinfo_xml_chunks(chunks):
    """Reassemble VPD XML/plist chunks and parse sanitized SysInfoExtended."""
    blob = b"".join(chunks).rstrip(b"\x00\xff \t\r\n")
    if not blob:
        return None
    # Trim trailing bytes after </plist> if any padding exists.
    end_tag = b"</plist>"
    idx = blob.find(end_tag)
    if idx != -1:
        blob = blob[: idx + len(end_tag)]
    parsed = plistlib.loads(blob)
    return sanitize_sysinfo(parsed)


def _scsi_inquiry_win32(handle, evpd, page_code, alloc_len):
    from ctypes import wintypes

    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel32.DeviceIoControl.argtypes = [
        ctypes.c_void_p, wintypes.DWORD, ctypes.c_void_p, wintypes.DWORD,
        ctypes.c_void_p, wintypes.DWORD, ctypes.POINTER(wintypes.DWORD), ctypes.c_void_p,
    ]
    kernel32.DeviceIoControl.restype = wintypes.BOOL

    data_buf = (ctypes.c_ubyte * alloc_len)()
    sptd_ws = _ScsiPassThroughDirectWithSense()
    ctypes.memset(ctypes.byref(sptd_ws), 0, ctypes.sizeof(sptd_ws))
    sptd_ws.sptd.Length = ctypes.sizeof(_ScsiPassThroughDirect)
    sptd_ws.sptd.CdbLength = 6
    sptd_ws.sptd.SenseInfoLength = 32
    sptd_ws.sptd.DataIn = SCSI_IOCTL_DATA_IN
    sptd_ws.sptd.DataTransferLength = alloc_len
    sptd_ws.sptd.TimeOutValue = 5
    sptd_ws.sptd.DataBuffer = ctypes.addressof(data_buf)
    sptd_ws.sptd.SenseInfoOffset = _ScsiPassThroughDirectWithSense.SenseBuf.offset
    sptd_ws.sptd.Cdb[0] = 0x12  # SCSI INQUIRY
    sptd_ws.sptd.Cdb[1] = 0x01 if evpd else 0x00
    sptd_ws.sptd.Cdb[2] = page_code & 0xFF
    sptd_ws.sptd.Cdb[3] = (alloc_len >> 8) & 0xFF
    sptd_ws.sptd.Cdb[4] = alloc_len & 0xFF

    returned = wintypes.DWORD(0)
    ok = kernel32.DeviceIoControl(
        handle,
        IOCTL_SCSI_PASS_THROUGH_DIRECT,
        ctypes.byref(sptd_ws),
        ctypes.sizeof(sptd_ws),
        ctypes.byref(sptd_ws),
        ctypes.sizeof(sptd_ws),
        ctypes.byref(returned),
        None,
    )
    if not ok:
        raise OSError(f"IOCTL_SCSI_PASS_THROUGH_DIRECT failed: winerr={ctypes.get_last_error()}")
    if sptd_ws.sptd.ScsiStatus != 0:
        raise OSError(f"SCSI INQUIRY failed: status=0x{sptd_ws.sptd.ScsiStatus:02x}")
    return bytes(data_buf[: sptd_ws.sptd.DataTransferLength])


def probe_scsi_vpd_win32(disk_number):
    """Query read-only SCSI INQUIRY + Apple VPD 0xC0/0xC2.. pages on Windows."""
    from ctypes import wintypes

    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel32.CreateFileW.argtypes = [
        wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD, ctypes.c_void_p,
        wintypes.DWORD, wintypes.DWORD, wintypes.HANDLE,
    ]
    kernel32.CreateFileW.restype = ctypes.c_void_p
    kernel32.CloseHandle.argtypes = [ctypes.c_void_p]
    kernel32.CloseHandle.restype = wintypes.BOOL

    path = f"\\\\.\\PhysicalDrive{int(disk_number)}"
    invalid = ctypes.c_void_p(-1).value
    handle = kernel32.CreateFileW(
        path, GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        None, OPEN_EXISTING, 0, None,
    )
    if not handle or handle == invalid:
        raise OSError(f"CreateFileW({path}) failed: winerr={ctypes.get_last_error()}")

    try:
        std_raw = _scsi_inquiry_win32(handle, evpd=False, page_code=0x00, alloc_len=96)
        std_info = parse_standard_inquiry(std_raw)

        # Some iPods (e.g. shuffle 4G) omit standard VPD page 0x00 and return CHECK CONDITION,
        # while supporting Apple VPD page 0xC0 directly.
        vpd00_pages = None
        try:
            vpd00_raw = _scsi_inquiry_win32(handle, evpd=True, page_code=0x00, alloc_len=252)
            vpd00_pages = parse_vpd_supported_pages(vpd00_raw)
        except OSError:
            vpd00_pages = None

        vpdc0_pages = []
        if vpd00_pages is None or 0xC0 in vpd00_pages:
            vpdc0_raw = _scsi_inquiry_win32(handle, evpd=True, page_code=0xC0, alloc_len=252)
            vpdc0_pages = parse_vpd_supported_pages(vpdc0_raw)

        xml_pages = [p for p in vpdc0_pages if p >= 0xC2]
        chunks = []
        for p in xml_pages:
            raw = _scsi_inquiry_win32(handle, evpd=True, page_code=p, alloc_len=252)
            chunks.append(parse_vpd_page_chunk(raw))

        sysinfo = parse_sysinfo_xml_chunks(chunks) if chunks else None
        return {
            "standard_inquiry": std_info,
            "vpd_00_pages": [f"0x{p:02x}" for p in vpd00_pages] if vpd00_pages is not None else "unsupported",
            "vpd_c0_pages": [f"0x{p:02x}" for p in vpdc0_pages],
            "sysinfo_extended": sysinfo,
        }
    finally:
        kernel32.CloseHandle(handle)


def normalize_windows_snapshot(snapshot):
    """Normalize raw PowerShell PnP/Disk/Volume JSON into sanitized ShuffleOS schema."""
    pnp_items = snapshot.get("pnp") or []
    disks = snapshot.get("disks") or []
    parts = snapshot.get("partitions") or []
    vols = snapshot.get("volumes") or []
    if isinstance(pnp_items, dict):
        pnp_items = [pnp_items]
    if isinstance(disks, dict):
        disks = [disks]
    if isinstance(parts, dict):
        parts = [parts]
    if isinstance(vols, dict):
        vols = [vols]

    usb_devices = []
    for dev in pnp_items:
        inst = dev.get("InstanceId")
        vid, pid = parse_vid_pid(inst)
        if vid != "05ac" or pid not in PIDS:
            continue
        usb_devices.append({
            "vid": vid,
            "pid": pid,
            "mode": PIDS[pid],
            "status": dev.get("Status"),
            "pnp_class": dev.get("Class"),
            "friendly_name": dev.get("FriendlyName"),
            "sanitized_instance_id": sanitize_instance_id(inst),
        })

    vol_by_letter = {v.get("DriveLetter"): v for v in vols if v.get("DriveLetter")}
    disk_entries = []
    for d in disks:
        num = d.get("Number")
        d_parts = []
        for p in parts:
            if p.get("DiskNumber") != num:
                continue
            letter = p.get("DriveLetter")
            vol = vol_by_letter.get(letter) if letter else None
            d_parts.append({
                "partition_number": p.get("PartitionNumber"),
                "offset": p.get("Offset"),
                "size": p.get("Size"),
                "mbr_type": p.get("MbrType"),
                "filesystem_type": vol.get("FileSystemType") if vol else None,
                "allocation_unit_size": vol.get("AllocationUnitSize") if vol else None,
                "health_status": vol.get("HealthStatus") if vol else None,
            })
        disk_entries.append({
            "disk_number": num,
            "friendly_name": d.get("FriendlyName"),
            "manufacturer": (d.get("Manufacturer") or "").strip(),
            "model": (d.get("Model") or "").strip(),
            "firmware_revision": (d.get("FirmwareVersion") or "").strip(),
            "bus_type": d.get("BusType"),
            "size": d.get("Size"),
            "logical_sector_size": d.get("LogicalSectorSize"),
            "physical_sector_size": d.get("PhysicalSectorSize"),
            "partition_style": d.get("PartitionStyle"),
            "operational_status": d.get("OperationalStatus"),
            "health_status": d.get("HealthStatus"),
            "partitions": d_parts,
        })

    return {
        "usb_devices": usb_devices,
        "disks": disk_entries,
        "firmware_family": None,
        "note": "Read-only Windows device inventory; serial numbers and GUIDs stripped.",
    }


def collect_windows(scsi_vpd=False):
    """Collect Windows PnP, disk geometry, and optional read-only SCSI VPD data."""
    ps_script = (
        "$pnp = @(Get-PnpDevice | Where-Object { ($_.Status -eq 'OK') -and $_.InstanceId -match 'VID_05AC' } | "
        "Select-Object Status, Class, FriendlyName, InstanceId); "
        "$disks = @(Get-Disk | Where-Object { $_.FriendlyName -match 'Apple iPod' -and $_.BusType -eq 'USB' } | "
        "Select-Object Number, FriendlyName, Manufacturer, Model, FirmwareVersion, BusType, Size, LogicalSectorSize, PhysicalSectorSize, PartitionStyle, OperationalStatus, HealthStatus); "
        "$nums = @($disks | ForEach-Object { $_.Number }); "
        "$parts = @(if ($nums.Count -gt 0) { Get-Partition -DiskNumber $nums -ErrorAction SilentlyContinue | Select-Object DiskNumber, PartitionNumber, DriveLetter, Offset, Size, MbrType }); "
        "$letters = @($parts | Where-Object { $_.DriveLetter } | ForEach-Object { $_.DriveLetter }); "
        "$vols = @(if ($letters.Count -gt 0) { Get-Volume -DriveLetter $letters -ErrorAction SilentlyContinue | Select-Object DriveLetter, FileSystemType, AllocationUnitSize, HealthStatus, Size, SizeRemaining }); "
        "@{ pnp = $pnp; disks = $disks; partitions = $parts; volumes = $vols } | ConvertTo-Json -Depth 5 -Compress"
    )
    res = subprocess.run(
        ["powershell", "-NoProfile", "-Command", ps_script],
        capture_output=True,
        text=True,
        check=True,
    )
    snapshot = json.loads(res.stdout) if res.stdout.strip() else {}
    report = normalize_windows_snapshot(snapshot)

    if scsi_vpd and report["disks"]:
        for disk in report["disks"]:
            try:
                vpd = probe_scsi_vpd_win32(disk["disk_number"])
                disk["scsi_vpd"] = vpd
                sysinfo = (vpd.get("sysinfo_extended") or {}).get("fields") or {}
                if "UpdaterFamilyID" in sysinfo and report["firmware_family"] is None:
                    report["firmware_family"] = sysinfo["UpdaterFamilyID"]
            except OSError as exc:
                disk["scsi_vpd_error"] = str(exc)

    return report


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--scsi-vpd", action="store_true", help="Issue read-only SCSI INQUIRY + VPD 0xC0.. probe (requires Administrator on Windows)")
    args = p.parse_args()
    if sys.platform != "win32":
        raise SystemExit("win_device_report.py must run on Windows; use tools/device_report.py on Linux.")
    report = collect_windows(scsi_vpd=args.scsi_vpd)
    print(json.dumps(report, indent=2))
    has_dev = bool(report["usb_devices"] or report["disks"])
    raise SystemExit(0 if has_dev else 2)


if __name__ == "__main__":
    main()
