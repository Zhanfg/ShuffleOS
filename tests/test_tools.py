import hashlib
import io
import pathlib
import tempfile
import unittest
import zipfile

from tools import firmware, usb_inventory

class FirmwareTests(unittest.TestCase):
    def test_valid_and_tampered(self):
        with tempfile.TemporaryDirectory() as td:
            p = pathlib.Path(td) / "sample.ipsw"
            with zipfile.ZipFile(p, "w") as z:
                z.writestr("Bootloader.rb3", b"synthetic fixture")
            data = p.read_bytes()
            entry = (p.name, hashlib.sha1(data).hexdigest(), len(data), "")
            result = firmware.inspect(p, entry)
            self.assertEqual(result["members"][0]["name"], "Bootloader.rb3")
            self.assertEqual(result["sha256"], hashlib.sha256(data).hexdigest())
            p.write_bytes(data[:-1] + bytes([data[-1] ^ 1]))
            with self.assertRaises(ValueError):
                firmware.inspect(p, entry)

    def test_wrong_size(self):
        with tempfile.TemporaryDirectory() as td:
            p = pathlib.Path(td) / "bad"
            p.write_bytes(b"x")
            with self.assertRaises(ValueError):
                firmware.inspect(p, ("bad", "0"*40, 2, ""))

    def test_catalog(self):
        self.assertEqual(set(firmware.CATALOG), {"134", "135", "136", "recovery"})
        for name, digest, size, url in firmware.CATALOG.values():
            self.assertEqual(len(digest), 40)
            self.assertGreater(size, 0)
            self.assertTrue(url.startswith("https://secure-appldnld.apple.com/"))

class UsbTests(unittest.TestCase):
    def test_filter_and_privacy(self):
        with tempfile.TemporaryDirectory() as td:
            root = pathlib.Path(td)
            for i, (vid, pid) in enumerate([("05ac","1303"), ("05ac","1233"), ("05ac","1302"), ("9999","1303"), ("invalid","1303")]):
                path = root / str(i)
                path.mkdir()
                for k,v in {"idVendor":vid,"idProduct":pid,"bcdDevice":"0100","serial":"private"}.items():
                    (path / k).write_text(v)
            result = usb_inventory.scan(root)
            self.assertEqual([x["mode"] for x in result], ["normal","dfu"])
            self.assertTrue(all(x["firmware_family"] is None for x in result))
            self.assertTrue(all("serial" not in x for x in result))

if __name__ == "__main__":
    unittest.main()
