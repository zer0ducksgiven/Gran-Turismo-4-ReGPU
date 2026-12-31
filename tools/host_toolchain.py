"""Where the game build finds LLVM and the Windows SDK, on a Windows or a Linux host (docs/GAME-BUILD.md).

LLVM: tools/llvm/bin, or the folder in GT4_LLVM. Windows names its tools *.exe; Linux doesn't.

The Windows SDK and MSVC headers and libraries the port's runtime is compiled against:
- GT4_WINSDK, or on a host other than Windows tools/winsdk: a folder that `xwin splat` made (linux/build.sh
  fetches it): crt/include, sdk/include/{um,shared,ucrt}, sdk/lib/um/<x86|x86_64>
- otherwise the installed Windows Kits and Visual Studio under Program Files (x86)

The tests' and checkers' own small programs are Windows ones too, built and run on either system (tests/cross.sh):
  host_toolchain.py arches                 the targets that can be here: i686 x86_64, on Linux x86_64 alone
  host_toolchain.py clang ARCH ARGS...     clang for that target, with the headers and libraries it needs here
  host_toolchain.py run PROGRAM.exe ...    runs it: on Linux through Proton or Wine
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WINDOWS = os.name == "nt"
NOISE = re.compile(r"(ntsync|fsync|esync|ProtonFixes|Proton|wineserver|pressure-vessel)\b.*|\s*$")  # Proton's own lines


def llvm_bin():
    return Path(os.environ.get("GT4_LLVM") or ROOT / "tools" / "llvm" / "bin")


def llvm(tool):
    """An LLVM tool by its plain name (clang, lld-link, llvm-nm, llvm-lib, ...)."""
    return llvm_bin() / (tool + ".exe" if WINDOWS else tool)


def xwin_root():
    """The xwin splat to use, or None for the installed Windows SDK."""
    env = os.environ.get("GT4_WINSDK")
    if env:
        return Path(env)
    return None if WINDOWS else ROOT / "tools" / "winsdk"


def _program_files():
    return Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"))


def include_dirs():
    """The Windows SDK's um, shared and ucrt headers, then MSVC's. Pass them with -idirafter: clang's own
    headers (its intrinsics above all) must answer first, as they do when clang finds these itself. MSVC's
    <emmintrin.h> declares _mm_* as functions that nothing defines."""
    x = xwin_root()
    if x is not None:
        dirs = [x / "sdk" / "include" / "um", x / "sdk" / "include" / "shared", x / "sdk" / "include" / "ucrt",
                x / "crt" / "include"]
        missing = [d for d in dirs if not d.is_dir()]
        if missing:
            sys.exit(f"Windows SDK headers not found in {x} ({missing[0]}): linux/build.sh fetches them, or set GT4_WINSDK")
        return [d.as_posix() for d in dirs]
    kits = _program_files() / "Windows Kits" / "10" / "Include"
    sdk = sorted(kits.iterdir(), reverse=True)[0] if kits.is_dir() else None
    if sdk is None:
        sys.exit("Windows SDK headers not found (Windows Kits 10)")
    msvc = next(iter(sorted((_program_files() / "Microsoft Visual Studio" / "2022").glob("*/VC/Tools/MSVC/*/include"),
                            reverse=True)), None)
    if msvc is None:
        sys.exit("MSVC headers not found")
    return [(sdk / "um").as_posix(), (sdk / "shared").as_posix(), (sdk / "ucrt").as_posix(), msvc.as_posix()]


def sdk_lib(name, arch="x86"):
    """A Windows SDK import library (um) for arch x86 or x64."""
    x = xwin_root()
    if x is not None:
        lib = x / "sdk" / "lib" / "um" / ("x86_64" if arch == "x64" else arch) / name
        if lib.exists():
            return str(lib)
        sys.exit(f"Windows SDK {arch} {name} not found in {x}")
    base = _program_files() / "Windows Kits" / "10" / "Lib"
    for ver in sorted(base.iterdir(), reverse=True):
        lib = ver / "um" / arch / name
        if lib.exists():
            return str(lib)
    sys.exit(f"Windows SDK {arch} {name} not found")


def arches():
    """The Windows targets a program can be built and run for here. xwin's libraries (linux/build.sh) are x64 only."""
    x = xwin_root()
    return [a for a in ("i686", "x86_64") if x is None or (x / "crt" / "lib" / ("x86" if a == "i686" else a)).is_dir()]


def target(arch, link=True):
    """What clang needs before the sources to build a Windows program for arch here. On Windows it finds the rest itself."""
    x = xwin_root()
    args = [f"--target={arch}-pc-windows-msvc"]
    if x is not None:
        args += [a for d in include_dirs() for a in ("-idirafter", d)]
        if link:
            lib = "x86" if arch == "i686" else arch
            args += ["-fuse-ld=lld", *(f"-Wl,/libpath:{(x / d / lib).as_posix()}" for d in ("crt/lib", "sdk/lib/ucrt", "sdk/lib/um"))]
    return args


def runner():
    """(the command to put before a Windows program, the environment it runs in)"""
    if WINDOWS:
        return [], dict(os.environ)
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import gt4_auto
    env = dict(os.environ, WINEDEBUG=os.environ.get("WINEDEBUG", "-all"), PROTON_LOG="0")
    proton = gt4_auto.find_proton()
    if proton:
        folder = gt4_auto.compat_data(proton, os.environ)  # (the same Wine folder per Proton the test games run in)
        folder.mkdir(parents=True, exist_ok=True)
        env.setdefault("STEAM_COMPAT_CLIENT_INSTALL_PATH", str(Path.home() / ".steam/steam"))
        env["STEAM_COMPAT_DATA_PATH"] = str(folder)
        return [str(proton), "runinprefix"], env  # ("run" puts Steam's starter between, which drops the output)
    wine = os.environ.get("GT4_WINE") or shutil.which("wine")
    if not wine:
        sys.exit("no Proton or Wine to run a Windows program with (set PROTON)")
    env.setdefault("WINEPREFIX", str(ROOT / "build" / "test-wine"))
    return [wine], env


def run(program, *args):
    """Runs a Windows program built here. (exit code, what it wrote to its standard output, and to its errors)"""
    before, env = runner()
    # (through files: Proton's programs lose what they write to a pipe)
    with tempfile.TemporaryFile() as out, tempfile.TemporaryFile() as err:
        rc = subprocess.run([*before, os.path.abspath(program), *map(str, args)], env=env, stdin=subprocess.DEVNULL, stdout=out, stderr=err).returncode
        out.seek(0), err.seek(0)
        said = err.read().decode(errors="replace").splitlines()
        return rc, out.read().decode(errors="replace").replace("\r\n", "\n"), "\n".join(line for line in said if not NOISE.match(line))


if __name__ == "__main__":
    if sys.argv[1:2] == ["arches"]:
        print(*arches())
    elif sys.argv[1:2] == ["clang"]:
        link = not {"-c", "-fsyntax-only", "-S", "-E"} & set(sys.argv)
        sys.exit(subprocess.run([str(llvm("clang")), *target(sys.argv[2], link), *sys.argv[3:]]).returncode)
    elif sys.argv[1:2] == ["run"]:
        code, said, problems = run(*sys.argv[2:])
        sys.stdout.write(said), sys.stderr.write(problems + "\n" if problems else "")
        sys.exit(code)
    else:  # what the build would use
        print("llvm   ", llvm_bin())
        print("headers", *include_dirs(), sep="\n  ")
