"""Tests of Discord's status on Linux: the relay between the game under Proton and Linux Discord's socket
(src/host/discord_relay.cpp), against a stand-in for Discord. The player's own Discord is never touched.

  python3 tests/linux/test_discord_relay.py

TestRelay runs the relay's Linux side by itself. TestProton builds the game's Discord code (discord_status.cpp) with
tools/llvm and tools/winsdk (linux/build.sh setup) and runs it under Proton, and is skipped without them. PROTON and
GT4_COMPATDATA pick the Proton and its prefix, as for the game.
"""
import json
import os
import re
import secrets
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import gt4_auto  # noqa: E402
import host_toolchain  # noqa: E402

SOURCE = (ROOT / "src/host/discord_relay.cpp").read_text(encoding="utf-8")
RELAY = re.search(r'R"PY\((.*?)\)PY"', SOURCE, re.S).group(1)


def listen(path):
    path.parent.mkdir(parents=True, exist_ok=True)
    s = socket.socket(socket.AF_UNIX)
    s.bind(str(path))
    s.listen(4)
    s.settimeout(60)
    return s


def exactly(c, n):
    data = b""
    while len(data) < n:
        more = c.recv(n - len(data))
        if not more:
            raise EOFError
        data += more
    return data


def frame(c):
    op, size = struct.unpack("<II", exactly(c, 8))
    return op, json.loads(exactly(c, size))


def send(c, op, body):
    raw = json.dumps(body).encode()
    c.sendall(struct.pack("<II", op, len(raw)) + raw)


class Temp(unittest.TestCase):
    def setUp(self):
        # (a socket's path has room for 108 characters: straight in /tmp)
        self.dir = Path(tempfile.mkdtemp(prefix="gt4_discord_", dir="/tmp"))
        self.addCleanup(shutil.rmtree, self.dir, True)


class TestRelay(Temp):
    def start(self, *path, env=None):
        """The relay started as the game starts it: the game's end of it, once it has said its token."""
        with socket.create_server(("127.0.0.1", 0)) as server:
            server.settimeout(10)
            token = secrets.token_hex(16)
            self.relay = subprocess.Popen(["python3", "-I", "-c", RELAY, str(server.getsockname()[1]), token, *map(str, path)],
                                          env={**os.environ, **(env or {})})
            self.addCleanup(self.relay.wait)
            self.addCleanup(self.relay.kill)
            game, _ = server.accept()
        self.addCleanup(game.close)
        game.settimeout(10)
        self.assertEqual(exactly(game, 32).decode(), token)
        return game

    def test_command_line_safe(self):
        """The script goes through a Windows command line, inside double quotes."""
        self.assertNotRegex(RELAY, r'["\\]')

    def test_passes_both_ways_and_ends_with_the_game(self):
        with listen(self.dir / "discord-ipc-0") as server:
            game = self.start(self.dir / "discord-ipc-0")
            discord, _ = server.accept()
        with discord:
            discord.settimeout(10)
            self.assertEqual(exactly(game, 1), b"+")
            big = os.urandom(200_000)
            threading.Thread(target=game.sendall, args=(big,), daemon=True).start()
            self.assertEqual(exactly(discord, len(big)), big)
            discord.sendall(b"answer")
            self.assertEqual(exactly(game, 6), b"answer")
            game.close()
            self.assertEqual(discord.recv(1), b"")
            self.assertEqual(self.relay.wait(10), 0)

    def test_ends_with_discord(self):
        with listen(self.dir / "discord-ipc-0") as server:
            game = self.start(self.dir / "discord-ipc-0")
            server.accept()[0].close()
        self.assertEqual(exactly(game, 1), b"+")
        self.assertEqual(game.recv(1), b"")
        self.assertEqual(self.relay.wait(10), 0)

    def test_waits_for_discord(self):
        """Discord started after the game: found within a few seconds, and nothing said until then."""
        game = self.start(self.dir / "discord-ipc-0")
        game.settimeout(1)
        with self.assertRaises(TimeoutError):
            game.recv(1)
        game.settimeout(10)
        with listen(self.dir / "discord-ipc-0"):
            self.assertEqual(exactly(game, 1), b"+")

    def test_ends_with_the_game_while_waiting(self):
        self.start(self.dir / "discord-ipc-0").close()
        self.assertEqual(self.relay.wait(3), 0)

    def test_finds_discord_in_each_place(self):
        """The runtime folder as a package, a Flatpak and a Snap use it, past a socket nobody listens on any more."""
        for n, place in enumerate(("discord-ipc-0", "discord-ipc-3", "app/com.discordapp.Discord/discord-ipc-0",
                                   ".flatpak/dev.vencord.Vesktop/xdg-run/discord-ipc-0", "snap.discord/discord-ipc-0")):
            with self.subTest(place):
                run = self.dir / str(n)
                if place != "discord-ipc-0":
                    listen(run / "discord-ipc-0").close()
                with listen(run / place) as server:
                    game = self.start(env={"XDG_RUNTIME_DIR": str(run)})
                    server.settimeout(5)
                    server.accept()[0].close()
                    self.assertEqual(exactly(game, 1), b"+")


@unittest.skipIf(os.name == "nt", "Linux only")
class TestProton(Temp):
    def build(self):
        clang, sdk = host_toolchain.llvm("clang-cl"), host_toolchain.xwin_root()
        if not clang.is_file() or not sdk.is_dir():
            self.skipTest("no tools/llvm or tools/winsdk (linux/build.sh setup)")
        exe = self.dir / "discord_status.exe"
        includes = [a for d in host_toolchain.include_dirs() for a in ("/imsvc", d)]
        libs = [f"/libpath:{sdk / d}" for d in ("crt/lib/x86_64", "sdk/lib/um/x86_64", "sdk/lib/ucrt/x86_64")]
        r = subprocess.run([str(clang), "--target=x86_64-pc-windows-msvc", "/nologo", "/std:c++20", "/EHsc", "/MT", "-fuse-ld=lld",
                            "/DNOMINMAX", "/DWIN32_LEAN_AND_MEAN", "/D_CRT_SECURE_NO_WARNINGS", "/DUNICODE", "/D_UNICODE", *includes,
                            f"/I{ROOT / 'src'}", f"/I{ROOT / 'src/host'}", str(ROOT / "tests/linux/discord_status.cpp"),
                            str(ROOT / "src/host/discord.cpp"), str(ROOT / "src/host/discord_relay.cpp"), f"/Fo{self.dir}/",
                            f"/Fe{exe}", "/link", *libs, "ws2_32.lib", "bcrypt.lib", "advapi32.lib"], capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        return exe

    def test_status_reaches_discord(self):
        proton = gt4_auto.find_proton()
        if not proton:
            self.skipTest("no Proton here")
        exe, log = self.build(), self.dir / "log.txt"
        prefix = Path(os.environ.get("GT4_COMPATDATA", str(Path.home() / ".gt4-linux/compatdata")))  # (as GT4Instance)
        prefix.mkdir(parents=True, exist_ok=True)
        path = self.dir / "discord-ipc-0"
        env = {**os.environ, "STEAM_COMPAT_DATA_PATH": str(prefix), "GT4_DISCORD": "1", "GT4_DISCORD_SOCKET": str(path),
               "PROTON_USE_XALIA": "0"}
        env.setdefault("STEAM_COMPAT_CLIENT_INSTALL_PATH", str(Path.home() / ".steam/steam"))
        with listen(path) as server, open(self.dir / "proton.log", "w") as said:
            game = subprocess.Popen([str(proton), "run", str(exe), gt4_auto.to_wine_path(log), "8"], env=env, stdout=said, stderr=said)
            self.addCleanup(game.wait)
            self.addCleanup(game.kill)
            try:
                discord, _ = server.accept()
            except TimeoutError:
                self.fail("the game never reached Discord's socket: " + (log.read_text() if log.is_file() else "no log"))
            with discord:
                discord.settimeout(10)
                op, hello = frame(discord)
                self.assertEqual((op, hello["v"], hello["client_id"]), (0, 1, "1583192548493500458"))
                send(discord, 1, {"cmd": "DISPATCH", "evt": "READY", "data": {"v": 1}})
                op, sent = frame(discord)
                self.assertEqual((op, sent["cmd"]), (1, "SET_ACTIVITY"))
                activity = sent["args"]["activity"]
                self.assertEqual((activity["details"], activity["state"]), ("GT Mode", "In the garage"))
                send(discord, 1, {"cmd": "SET_ACTIVITY", "evt": None, "nonce": sent["nonce"]})
                discord.settimeout(20)
                self.assertEqual(discord.recv(1), b"", "the relay outlived the game")
        self.assertIn("discord: connected", log.read_text())


if __name__ == "__main__":
    unittest.main()
