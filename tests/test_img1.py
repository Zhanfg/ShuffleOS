import unittest
import struct
from tools.img1_inventory import inspect_img1

class Img1Tests(unittest.TestCase):
    def test_header(self):
        data=bytearray(128)
        struct.pack_into("<4s3sB5I",data,0,b"8443",b"2.0",3,0,8,0,0,0)
        r=inspect_img1(data)
        self.assertEqual(r["body_length_field"],8)
        self.assertFalse(r["verified_signature"])
    def test_short(self):
        self.assertIsNone(inspect_img1(b"84432.0"))
        self.assertIsNone(inspect_img1(b"\0"*100,-1))
    def test_bad_magic(self):
        self.assertIsNone(inspect_img1(b"\0"*100))
    def test_large_body(self):
        data=bytearray(100)
        struct.pack_into("<4s3sB5I",data,0,b"8443",b"2.0",3,0,0xffffffff,0,0,0)
        self.assertFalse(inspect_img1(data)["body_length_within_remaining_file"])
