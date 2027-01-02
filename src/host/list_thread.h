// The picture's command list written by a thread of its own (GT4_LIST_THREAD).
//
// About half of the renderer thread's time in a race is the graphics driver's: every state set, draw and barrier is
// a call into it. ListRecorder stands in for the command list: a call only notes itself in a ring, and the list's thread
// makes the real ones, in order, while the renderer goes on with the next draws. The presenter hands a list to
// the queue once its Close was made (Until).
//
// What a call points at is copied here, all but what D3D12 itself has to find as it was until the GPU is done
// (resources, pipelines, the shader-visible descriptors). The descriptors of render targets and depth buffers are read as the
// call is made, so Drain() comes before one is written over. Calls no picture makes, and lists asked for a newer
// interface (QueryInterface), go to the list itself, the thread's work done first.
#pragma once
#include <cstdint>
#include <d3d12.h>

namespace host::list_thread
{
bool On(); // (asked once: before the first list)
// The stand-in for `real`, open on `allocator`; the last picture's list must be closed
ID3D12GraphicsCommandList* Begin(ID3D12GraphicsCommandList* real, ID3D12CommandAllocator* allocator);
uint64_t Closed();          // the list closed last, for Until (renderer thread)
void Until(uint64_t closed); // that list is written to its end (any thread)
void Drain();               // every call so far is made (renderer thread)
// A ray tracing structure's build, which ID3D12GraphicsCommandList has no call for (asked for the interface that has, a list is written
// without the thread from there on). Of one geometry, if it is of triangles
#if !GT4_MACOS
void BuildStructure(ID3D12GraphicsCommandList* list, const D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC& d);
#endif
}
