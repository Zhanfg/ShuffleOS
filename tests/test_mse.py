import struct
import unittest
from tools.mse_inventory import mse_directory, observations, key_structure

class MseTests(unittest.TestCase):
    def sample(self):
        data=bytearray(4096)
        struct.pack_into("<4sI",data,0x100,b"]ih[",0x200)
        struct.pack_into("<4s4s8I",data,0x200,b"DNAN",b"soso",0,1024,512,0,0,0,0,0)
        return data
    def test_directory(self):
        r=mse_directory(self.sample())
        self.assertEqual(r["status"],"recognized_records")
        self.assertEqual(r["sections"][0]["name"],"osos")
    def test_invalid(self):
        d=self.sample()
        struct.pack_into("<I",d,0x104,0xffffffff)
        with self.assertRaises(ValueError): mse_directory(d)
    def test_unknown(self):
        self.assertEqual(mse_directory(b"")["status"],"unknown_header")
    def test_oversized_record(self):
        d=self.sample()
        struct.pack_into("<I",d,0x210,0xffffffff)
        with self.assertRaises(ValueError): mse_directory(d)

    def test_marker_limit(self):
        self.assertEqual(len(observations(b"8443"*20)["8443"]),12)

    def test_manifest_schema(self):
        self.assertEqual(key_structure({"a":{"b":3}}),{"a":{"b":"int"}})

    def test_nand_at_zero(self):
        d=bytearray(1024)
        struct.pack_into("<4s4s8I",d,0,b"DNAN",b"soso",0,512,128,0,0,0,0,0)
        r=mse_directory(d)
        self.assertEqual(r["layout"],"nand_at_zero")
        self.assertEqual(r["sections"][0]["name"],"osos")
