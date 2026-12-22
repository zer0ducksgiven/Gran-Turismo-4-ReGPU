"""The Auction's music (docs/AUCTION.md): assets/auction_song.mid as bytes in src/hal/auction_song.h. Whose it is and its
licence: assets/auction_song.txt.

Run after changing it:  py -3 -I tools/auction_song.py
"""
import pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
data = (ROOT / "assets/auction_song.mid").read_bytes()
rows = [",".join(map(str, data[i:i + 40])) for i in range(0, len(data), 40)]
text = '#pragma once\n// The Auction\'s music (tools/auction_song.py): "maybe" by Fredrik Johansson, CC BY-SA 4.0 (assets/auction_song.txt)\n'
text += "inline constexpr unsigned char kAuctionSong[] = {\n" + ",\n".join(rows) + "\n};\n"
(ROOT / "src/hal/auction_song.h").write_text(text, encoding="utf-8", newline="\n")
