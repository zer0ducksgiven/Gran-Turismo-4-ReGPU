// The LZMA reader's own header (libchdr's, for src/host/cabin_pack.cpp), which off Windows brings names of its own for a few
// Windows types: win32.h has them already, one of another kind (DWORD_PTR), so they go by other names here.
#pragma once
#define DWORD_PTR lzma_DWORD_PTR
#include_next <LzmaDec.h>
#undef DWORD_PTR
#undef HRESULT // (a macro there; win32.h's type again)
#undef VOID
