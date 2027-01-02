"""The user's disc image as the single layer ("DVD5") copies people have: what those leave out is the second layer, which
holds GT4L1.VOL, the films."""
import os
import struct
from pathlib import Path

SECTOR = 2048


def copy(source, to, start, size):
    """size bytes of source from start on, to the same place in to (on btrfs and XFS they share the disk's blocks)."""
    while size > 0:
        try:
            n = os.copy_file_range(source.fileno(), to.fileno(), min(size, 1 << 30), start, start)
        except (AttributeError, OSError):  # Windows, or two file systems
            source.seek(start), to.seek(start)
            n = to.write(source.read(min(size, 16 << 20)))
        if not n:
            raise EOFError(f"{source.name} ends at {start}")
        start, size = start + n, size - n


def single_layer(disc, out, films=False):
    """disc's first layer alone, as an image of its own at out. films: GT4L1.VOL is in it too, beside GT4.VOL."""
    with open(disc, "rb") as f, open(out, "w+b") as to:
        def sector(n):
            f.seek(n * SECTOR)
            return bytearray(f.read(SECTOR))
        first = sector(16)
        second_at = struct.unpack_from("<I", first, 80)[0]  # the second layer's volume descriptor: its sector 16
        second = sector(second_at)
        if second[1:6] != b"CD001":
            raise ValueError(f"{disc} has no second layer")
        if not films:
            copy(f, to, 0, second_at * SECTOR)
            return Path(out)
        # the whole image, as one file system: the film archive's entry from the second layer's folder into the first's
        copy(f, to, 0, os.path.getsize(disc))
        layer = second_at - 16
        films_folder = sector(layer + struct.unpack_from("<I", second, 158)[0])
        at = 0
        while films_folder[at + 33:at + 33 + films_folder[at + 32]] != b"GT4L1.VOL;1":
            at += films_folder[at]
        entry = films_folder[at:at + films_folder[at]]
        lsn = struct.unpack_from("<I", entry, 2)[0] + layer
        entry[2:10] = struct.pack("<I", lsn) + struct.pack(">I", lsn)
        root_at, root_size = struct.unpack_from("<I", first, 158)[0], struct.unpack_from("<I", first, 166)[0]
        root = sector(root_at)
        end = 0
        while root[end]:
            end += root[end]
        root[end:end + len(entry)] = entry
        size = struct.pack("<I", SECTOR) + struct.pack(">I", SECTOR)
        root[10:18] = first[166:174] = size
        for where, what in ((16, first), (root_at, root), (second_at, bytes(SECTOR))):
            to.seek(where * SECTOR)
            to.write(what)
    return Path(out)
