import plistlib
import unittest

from tools.win_device_report import (
    normalize_windows_snapshot,
    parse_standard_inquiry,
    parse_sysinfo_xml_chunks,
    parse_vid_pid,
    parse_vpd_supported_pages,
    sanitize_instance_id,
)


class WinDeviceReportTests(unittest.TestCase):
    def test_sanitize_instance_id_and_vid_pid(self):
        inst = "USB\\VID_05AC&PID_1303\\SYNTHETIC_SERIAL_XYZ"
        self.assertEqual(parse_vid_pid(inst), ("05ac", "1303"))
        self.assertEqual(sanitize_instance_id(inst), "USB\\VID_05AC&PID_1303\\<REDACTED>")
        self.assertNotIn("SYNTHETIC_SERIAL_XYZ", sanitize_instance_id(inst))

    def test_normalize_snapshot_redacts_serials(self):
        snap = {
            "pnp": [
                {
                    "Status": "OK",
                    "Class": "USB",
                    "FriendlyName": "USB Mass Storage Device",
                    "InstanceId": "USB\\VID_05AC&PID_1303\\SECRET_SERIAL_123",
                },
                {
                    "Status": "OK",
                    "Class": "USB",
                    "FriendlyName": "Unrelated",
                    "InstanceId": "USB\\VID_1234&PID_5678\\OTHER",
                },
            ],
            "disks": [
                {
                    "Number": 2,
                    "FriendlyName": "Apple iPod",
                    "Manufacturer": "Apple   ",
                    "Model": "iPod            ",
                    "FirmwareVersion": "2.70",
                    "BusType": "USB",
                    "Size": 2018496512,
                    "LogicalSectorSize": 4096,
                    "PhysicalSectorSize": 4096,
                    "PartitionStyle": "MBR",
                    "OperationalStatus": "Online",
                    "HealthStatus": "Healthy",
                }
            ],
            "partitions": [
                {
                    "DiskNumber": 2,
                    "PartitionNumber": 1,
                    "DriveLetter": "F",
                    "Offset": 0,
                    "Size": 2018496512,
                    "MbrType": 4,
                }
            ],
            "volumes": [
                {
                    "DriveLetter": "F",
                    "FileSystemType": "FAT",
                    "AllocationUnitSize": 32768,
                    "HealthStatus": "Healthy",
                }
            ],
        }
        report = normalize_windows_snapshot(snap)
        self.assertEqual(len(report["usb_devices"]), 1)
        self.assertEqual(report["usb_devices"][0]["mode"], "normal")
        self.assertIsNone(report["firmware_family"])
        self.assertNotIn("SECRET_SERIAL_123", str(report))
        self.assertEqual(report["disks"][0]["partitions"][0]["allocation_unit_size"], 32768)

    def test_scsi_vpd_and_sysinfo_sanitization(self):
        std = bytearray(36)
        std[0] = 0x00
        std[1] = 0x80
        std[2] = 0x04
        std[8:16] = b"Apple   "
        std[16:32] = b"iPod            "
        std[32:36] = b"2.70"
        parsed_std = parse_standard_inquiry(bytes(std))
        self.assertEqual(parsed_std["vendor"], "Apple")
        self.assertEqual(parsed_std["revision"], "2.70")

        vpd_c0 = bytes([0x00, 0xC0, 0x00, 3, 0x00, 0xC0, 0xC2])
        self.assertEqual(parse_vpd_supported_pages(vpd_c0), [0x00, 0xC0, 0xC2])

        xml_payload = plistlib.dumps(
            {
                "UpdaterFamilyID": 135,
                "FamilyID": 133,
                "BuildID": 16941056,
                "AudioCodecs": {"MP3": {"MaxDataRate": 320}},
                "BinaryUpdateInformation": {"SerialNumber": "NESTED_SECRET", "Status": 1},
                "SerialNumber": "PRIVATE_SERIAL",
                "FireWireGUID": "PRIVATE_GUID",
            }
        )
        mid = len(xml_payload) // 2
        res = parse_sysinfo_xml_chunks([xml_payload[:mid], xml_payload[mid:] + b"\x00\x00"])
        self.assertEqual(res["fields"]["UpdaterFamilyID"], 135)
        self.assertEqual(res["fields"]["BuildID"], 16941056)
        self.assertEqual(res["fields"]["AudioCodecs"]["MP3"]["MaxDataRate"], 320)
        self.assertNotIn("NESTED_SECRET", str(res))
        self.assertNotIn("PRIVATE_SERIAL", str(res))
        self.assertNotIn("PRIVATE_GUID", str(res))
        self.assertNotIn("SerialNumber", res["schema"])


if __name__ == "__main__":
    unittest.main()
