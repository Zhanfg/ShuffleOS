import unittest
from tools.audio_evidence import profile,entropy
from tools.compare_audio_evidence import compare

class AudioEvidence(unittest.TestCase):
    def test_bounds(self):
        with self.assertRaises(ValueError):
            profile(b"abc",[{"name":"mp3d","stored_offset":2,"stored_length":2}])
    def test_metrics(self):
        s={"name":"mp3d","stored_offset":0,"stored_length":256}
        p=profile(bytes(range(256)),[s])["mp3d"]
        self.assertEqual(p["entropy"],8)
        self.assertEqual(p["zero_bytes"],1)
        self.assertEqual(p["classification"],"unverified")
        self.assertEqual(entropy(b"\0"*256),0)
    def test_comparison(self):
        s={"name":"mp3d","stored_offset":0,"stored_length":3}
        r=lambda data:{"file":"fixture","details":{"mse":{"audio_evidence":profile(data,[s])}}}
        self.assertTrue(compare([r(b"abc"),r(b"abc")])["mp3d"]["same_hash"])
        self.assertFalse(compare([r(b"abc"),r(b"abd")])["mp3d"]["same_hash"])
