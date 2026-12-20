"""The Z-tune logo of the title screen: assets/ztune_title_logo.png -> src/hal/ztune_logo.h (its PNG bytes).

Run after changing the picture:  py -3 -I tools/ztune_logo_h.py
"""
import pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
data = (ROOT / "assets/ztune_title_logo.png").read_bytes()
rows = [", ".join(str(b) for b in data[i:i + 32]) for i in range(0, len(data), 32)]
(ROOT / "src/hal/ztune_logo.h").write_text(
    "#pragma once\n// The Z-tune logo of the title screen (assets/ztune_title_logo.png, by tools/ztune_logo_h.py): PNG bytes\n"
    "inline constexpr unsigned char kZtuneLogoPng[] = {\n" + ",\n".join(rows) + "\n};\n", encoding="utf-8", newline="\n")
print(len(data), "bytes")
