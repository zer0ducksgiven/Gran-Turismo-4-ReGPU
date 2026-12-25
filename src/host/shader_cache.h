// Shaders kept in the shader cache beside the exe (gs_renderer.cpp, gt4_shaders64.cache), for the passes with a source of
// their own (sslight, tonemap, envlight): compiled from the source once, read back on every later start.
#pragma once

#include <d3dcompiler.h>
#include <wrl/client.h>

// `source`'s program `entry` for `target`, from the cache if this very source was compiled before. `group` names the
// source (16 letters at most), and what `defines` makes of it. On failure false, and what the compiler said in `errors`. Any thread.
bool CompileShaderCached(const char* group, const char* source, size_t length, const char* entry, const char* target,
                         Microsoft::WRL::ComPtr<ID3DBlob>& code, Microsoft::WRL::ComPtr<ID3DBlob>& errors, const D3D_SHADER_MACRO* defines = nullptr);
