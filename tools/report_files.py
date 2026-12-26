"""Reassemble and verify one report from an existing Git LFS checkout."""
import argparse
import hashlib
import json
from pathlib import Path


def verify(data, entry):
    if len(data) != entry["size"] or hashlib.sha256(data).hexdigest() != entry["sha256"]:
        raise ValueError(f"Incorrect size or checksum for {entry['name']}")
    return data


def read_files(folder):
    manifest = json.loads((folder / "manifest.json").read_bytes())
    names = ["diagnostics.json", "events.json"]
    if manifest["schema"] != 1 or [f["name"] for f in manifest["files"]] != names:
        raise ValueError("Unexpected report format")
    result = {}
    for entry in manifest["files"]:
        name = entry["name"]
        parts = entry["parts"]
        data = bytearray()
        for i, part in enumerate(parts, 1):
            filename = name if len(parts) == 1 else f"{name}.part{i:04d}"
            path = folder / filename
            if part["name"] != filename or path.is_symlink():
                raise ValueError("Unexpected report part")
            data.extend(verify(path.read_bytes(), part))
        result[name] = verify(data, entry)
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("number", type=int)
    parser.add_argument("--checkout", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    files = read_files(args.checkout / "reports" / str(args.number))
    args.out.mkdir(mode=0o700, parents=True, exist_ok=False)
    for name, data in files.items():
        (args.out / name).write_bytes(data)
