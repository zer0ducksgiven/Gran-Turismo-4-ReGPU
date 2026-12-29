"""What the unit tests read of a disc: unit_files.py GT4.iso FOLDER. Each course's objects behind a course's first bytes, sixteen courses whole, a car, and the cup."""
import pathlib
import re
import struct
import sys
import zlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
sys.dont_write_bytecode = True
from specdb import DB  # noqa: E402


def main():
    volume, to = DB(sys.argv[1]).vol, pathlib.Path(sys.argv[2])
    files = volume.ls()

    def get(name):
        d = volume.get(files[name])
        return zlib.decompressobj(-15).decompress(d[8:]) if d[:4] == b"\xc5\xee\xf7\xff" else d
    table = (ROOT / "src/hal/rygar/circuit_gates.h").read_text(encoding="utf-8")
    for name in sorted(set(re.findall(r'\{ "(\w+)", \d', table))):
        course = get("crs/" + name)
        at, = struct.unpack_from("<I", course, 0xBC)
        size, = struct.unpack_from("<I", course, at + 8)
        (to / ("crs_" + name)).write_bytes(bytes(0xBC) + struct.pack("<I", 0xC0) + course[at:at + size])
    for name in ("highspeedring", "tsukuba", "seattle", "r_autumn", "newyork", "yosemite", "kashiwa", "fisco", "grandvalley", "suzuka", "capri", "midfield", "trialmt", "route5_club", "paris_rally", "hongkong"):  # (a tunnel, and none; shadows of bridges painted on the road, and in its own colours; black pictures with bright corners; lamps, and flat ones; hills painted on the sky; tunnels; three painted as a night)
        (to / ("whole_" + name)).write_bytes(get("crs/" + name))
    (to / "car").write_bytes(get("car/lod/hond0002"))
    (to / "trophy.mdl").write_bytes(get("race/trophy.mdl"))
    (to / "silver.mdl").write_bytes(get("piece/prize/2nd.mdl"))


main()
