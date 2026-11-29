import pathlib
import tempfile
import unittest
from tools.device_report import collect

class DeviceReport(unittest.TestCase):
    def test_scope_and_privacy(self):
        with tempfile.TemporaryDirectory() as td:
            root=pathlib.Path(td);usb=root/"usb";blocks=root/"blocks"
            usb.mkdir();blocks.mkdir()
            dev=usb/"a";dev.mkdir()
            (dev/"idVendor").write_text("05ac");(dev/"idProduct").write_text("1303")
            (dev/"serial").write_text("do not report")
            actual=dev/"interface"/"block"/"disk";actual.mkdir(parents=True)
            (actual/"size").write_text("3900000")
            (actual/"ro").write_text("0")
            (blocks/"disk").symlink_to(actual)
            other=root/"unrelated";other.mkdir();(blocks/"other").symlink_to(other)
            d=collect(usb,blocks)["devices"]
            self.assertEqual(len(d),1)
            self.assertEqual(len(d[0]["block_devices"]),1)
            self.assertEqual(d[0]["block_devices"][0]["bytes"],1996800000)
            self.assertIsNone(d[0]["firmware_family"])
            self.assertNotIn("do not report",str(d))
