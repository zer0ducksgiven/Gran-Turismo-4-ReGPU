// The Mac's D3DCompile: HLSL to SPIR-V (glslang) to Metal shading language (SPIRV-Cross), in
// src/platform/macos/d3d12_sdl.cpp. A "compiled" shader is the Metal source plus what SDL3 GPU needs
// to know about its resources (d3d12_sdl.cpp's ShaderBlob).
#pragma once
#include "d3d12.h"
typedef struct _D3D_SHADER_MACRO_MAC { LPCSTR Name; LPCSTR Definition; } D3D_SHADER_MACRO_MAC;
struct ID3DInclude;
#define D3DCOMPILE_OPTIMIZATION_LEVEL3 (1 << 15)
#define D3DCOMPILE_DEBUG (1 << 0)
#define D3DCOMPILE_SKIP_OPTIMIZATION (1 << 2)
HRESULT D3DCompile(LPCVOID src, SIZE_T size, LPCSTR name, const D3D_SHADER_MACRO* defines, ID3DInclude* include, LPCSTR entry, LPCSTR target, UINT flags1, UINT flags2,
                   ID3DBlob** code, ID3DBlob** errors);
HRESULT D3DCreateBlob(SIZE_T size, ID3DBlob** blob);
