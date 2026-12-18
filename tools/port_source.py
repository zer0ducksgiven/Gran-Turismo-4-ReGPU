"""Translate reviewed decomp names to the spellings used by native code and overrides."""
import functools
import re
from pathlib import Path

SYMBOLS = Path(__file__).resolve().parents[1] / "third_party/gt4-decomp/config/symbol_addrs.txt"
# Same token boundaries as the decomp's symbols.rename_text, including asm labels.
_TOKEN = re.compile(r'''"(?:[^"\\\n]|\\.)*"|'(?:[^'\\\n]|\\.)*'|\b[A-Za-z_]\w*\b''')
_REVIEWED = re.compile(r"^\s*(\w+)\s*=\s*0x[\da-fA-F]+;\s*// type:func reviewed source:(\w+)\b", re.M)


@functools.lru_cache(maxsize=1)
def aliases():
    """Only explicit source aliases participate. Earlier named functions keep their names."""
    if not SYMBOLS.exists():
        return {}
    pairs = _REVIEWED.findall(SYMBOLS.read_text(encoding="utf-8"))
    names = dict(pairs)
    if len(names) != len(pairs) or len(set(names.values())) != len(pairs):
        raise ValueError(f"ambiguous native function aliases in {SYMBOLS}")
    return names


def native_path(rel):
    """The relative path used for overrides, holds, generated sources and objects."""
    stem, dot, ext = rel.rpartition(".")
    directory, slash, name = stem.rpartition("/")
    return directory + slash + aliases().get(name, name) + dot + ext


def native_text(text):
    """Keep calls and declarations consistent with the symbol names in native overrides."""
    names = aliases()
    if not names:
        return text
    # GCC/Clang include the parameter struct tag in the mangled names of C++ casts.
    # Keep the NodeB ** spelling used by the native function table and overrides.
    if "HandleCastSource" in text:
        names = {**names, "HandleCastSource": "NodeB"}
    return _TOKEN.sub(lambda m: names.get(m[0], m[0]), text)
