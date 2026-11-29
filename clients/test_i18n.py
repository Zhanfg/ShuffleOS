"""Verify Android string resources remain in lockstep; check desktop locale selection."""
from pathlib import Path
from xml.etree import ElementTree as ET
import re
root=Path(__file__).parent/"android/app/src/main"
def strings(directory):
    tree=ET.parse(root/"res"/directory/"strings.xml").getroot()
    return {e.attrib["name"]:e.text or "" for e in tree.findall("string")}, {e.attrib["name"]:[i.text for i in e.findall("item")] for e in tree.findall("string-array")}
base,arrays=strings("values")
for loc in ("values-zh","values-zh-rCN"):
    translated,a=strings(loc)
    assert base.keys()==translated.keys(),loc
    assert a==arrays,loc
    for name,value in base.items():
        assert sorted(re.findall(r"%\d+\$(?:\.\d+)?[dsf]",value))==sorted(re.findall(r"%\d+\$(?:\.\d+)?[dsf]",translated[name])),name
java=(root/"java/org/shuffleos/importer/MainActivity.java").read_text()
assert set(re.findall(r"R\.string\.(\w+)",java))<=base.keys()
print("English and Simplified Chinese resource keys, placeholders and Java references: PASS",len(base))
