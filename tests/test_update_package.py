import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import unittest
from tools.update_package import verify,TARGET

class UpdatePackage(unittest.TestCase):
    def test_signed_package_and_rejections(self):
        with tempfile.TemporaryDirectory() as td:
            root=Path(td);key=root/"key.pem";pub=root/"public.pem";m=root/"manifest.json";s=root/"manifest.sig";payload=root/"payload"
            subprocess.run(["openssl","genpkey","-algorithm","ED25519","-out",str(key)],check=True,capture_output=True)
            subprocess.run(["openssl","pkey","-in",str(key),"-pubout","-out",str(pub)],check=True,capture_output=True)
            data=b"synthetic non-flashable test payload";payload.write_bytes(data)
            doc={"schema":1,"target":TARGET,"channel":"beta","version":"0.1.0","sequence":2,"size":len(data),"sha256":hashlib.sha256(data).hexdigest()}
            def sign():
                m.write_text(json.dumps(doc))
                subprocess.run(["openssl","pkeyutl","-sign","-inkey",str(key),"-rawin","-in",str(m),"-out",str(s)],check=True,capture_output=True)
            sign()
            self.assertFalse(verify(m,s,payload,pub,1)["install_allowed"])
            with self.assertRaises(ValueError):verify(m,s,payload,pub,2)
            payload.write_bytes(data+b"x")
            with self.assertRaises(ValueError):verify(m,s,payload,pub,1)
            payload.write_bytes(data)
            m.write_bytes(m.read_bytes()+b" ")
            with self.assertRaises(ValueError):verify(m,s,payload,pub,1)
            doc["target"]="wrong-device";sign()
            with self.assertRaises(ValueError):verify(m,s,payload,pub,1)
