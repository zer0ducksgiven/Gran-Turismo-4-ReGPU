#pragma once
// Enhancements, PC font (ui_font): the game's text redrawn from a vector font, the user's own or a
// font installed on the PC, into the cells of GT4's glyph atlases at the sharp-UI scale. The game
// says which character each atlas cell holds as it draws (gt4_ui_font_seen, from the glyph routine in
// src/game/runtime/font_natives.c); each glyph is fitted to the original's cap height, baseline and
// ink centre, so the game's own layout (advances, kerning) stands and nothing moves.
#include <cstdint>
#include <string>
#include <vector>

namespace hal { struct GsTexture; }

struct UiGlyphImage
{
    uint32_t x = 0, y = 0, w = 0, h = 0; // in the S-times-larger texture's texels
    std::vector<uint32_t> rgba;          // RGBA8, w x h
};

// ui_font from gt4.ini, or GT4_UI_FONT over it: a font family installed on the PC, or a .ttf/.otf
// file (relative paths beside gt4pc.exe). Empty: off.
const std::wstring& UiFontName();
// The vector glyphs for texture tx, drawn from TEX0 tex0, S times larger; none when tx is not a glyph
// atlas the game has drawn text from (or no glyph fits). id: what made them (mixed into the cache key).
std::vector<UiGlyphImage> UiFontGlyphs(uint64_t tex0, const hal::GsTexture& tx, uint32_t S, uint64_t& id);
