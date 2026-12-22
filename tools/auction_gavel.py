"""The Auction's gavel (docs/AUCTION.md): assets/auction_gavel.wav, "Gavel, 2 blows" by Joseph Sardin, BigSoundBank.com no. 1589,
CC0 (https://bigsoundbank.com/gavel-2-blows-s1589.html), as it was downloaded: 48 kHz, 24 bits, one channel. Written to
src/hal/auction_gavel.h as 16-bit samples, from the first blow on.

Run after changing it:  py -3 -I tools/auction_gavel.py
"""
import pathlib
import struct

ROOT = pathlib.Path(__file__).resolve().parent.parent
data = (ROOT / "assets/auction_gavel.wav").read_bytes()
at, samples = 12, []
while at < len(data) - 8:
    size = struct.unpack_from("<I", data, at + 4)[0]
    if data[at:at + 4] == b"data":
        body = data[at + 8:at + 8 + size]
        samples = [int.from_bytes(body[i:i + 3], "little", signed=True) / (1 << 23) for i in range(0, len(body) - 2, 3)]
    at += 8 + size + (size & 1)
first = next(i for i, v in enumerate(samples) if abs(v) > 0.01)
last = max(i for i, v in enumerate(samples) if abs(v) > 0.0001)
out = [max(-32767, min(32767, round(v * 32767))) for v in samples[max(0, first - 48):last + 1]]
rows = [", ".join(map(str, out[i:i + 32])) for i in range(0, len(out), 32)]
text = '#pragma once\n// The Auction\'s gavel, 48 kHz mono (tools/auction_gavel.py): "Gavel, 2 blows" by Joseph Sardin, BigSoundBank.com, CC0\n'
text += "inline constexpr short kAuctionGavel[] = {\n" + ",\n".join(rows) + "\n};\n"
(ROOT / "src/hal/auction_gavel.h").write_text(text, encoding="utf-8", newline="\n")
print(len(out), "samples", round(len(out) / 48000, 2), "s")
