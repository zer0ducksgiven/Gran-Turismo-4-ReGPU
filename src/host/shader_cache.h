#pragma once
// The renderer's shader cache (gs_renderer.cpp, gt4_shaders64.cache beside the exe) for the shaders of its other files: compiled once a
// computer, not at every start. name: the entry point, with a prefix of the file's own ("env:"); text: a hash of the source, which
// a kept shader must have been made of. Safe on any thread.
#include <d3dcommon.h>

#include <cstdint>

uint64_t ShaderTextHash(const void* text, size_t size);
bool KeptShader(const char* name, uint64_t text, ID3DBlob** out);
void KeepShader(const char* name, uint64_t text, ID3DBlob* code);
