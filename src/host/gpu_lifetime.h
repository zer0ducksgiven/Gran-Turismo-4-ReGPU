#pragma once
struct ID3D12Device;
struct ID3D12GraphicsCommandList;
struct ID3D12CommandAllocator;
struct ID3D12Resource;

// GT4_GPU_LIFETIME=1 (test runs, gpu_lifetime.cpp): the log says when a picture in flight uses memory that is gone
bool GpuLifetimeOn();
void GpuLifetimeDevice(ID3D12Device* device); // once the device is made, before anything is made on it
void GpuLifetimeList(ID3D12GraphicsCommandList* list, ID3D12CommandAllocator* allocator); // the pictures' first (the methods are every list's)
void GpuLifetimeGone(ID3D12Resource* resource); // to the check it is gone, while its memory stays (GT4_TEST_FREE_EARLY=1: that it does tell)
void GpuLifetimeTell(); // between two pictures: a line now and then with how much was followed
