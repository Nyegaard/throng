#pragma once
#if defined (__APPLE__)
 #include "GpuMac.h"
#else
// The graphics card: Direct3D 12 compute, nothing else (no CUDA, no SDK to install).
// Any graphics card with DirectX 12 and shader model 6 will do.
//
//  Gpu      one per process, shared by every plugin instance: the device, a high-priority queue for sound and an
//           ordinary queue for pictures, so drawing never makes sound wait longer than it has to
//  Buffer   memory on the card, or memory both sides can see
//  Kernel   one compute shader. All kernels share one layout: b0 = settings, b1 = eight loose numbers, u0-u9 and t0-t3 = buffers
//  Line     a row of pre-recorded jobs. The audio thread only fills in numbers and presses go, which costs microseconds
#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace tf
{
template <class T> using Com = Microsoft::WRL::ComPtr<T>;

double nowMs();   // a steady clock in milliseconds

struct Buffer
{
    Com<ID3D12Resource> res;
    uint64_t bytes = 0;
    void* map = nullptr;              // only for memory the processor can see
    D3D12_GPU_VIRTUAL_ADDRESS at() const { return res != nullptr ? res->GetGPUVirtualAddress() : 0; }
    template <class T> T* as() const { return static_cast<T*> (map); }
    explicit operator bool() const { return res != nullptr; }
};

struct Kernel
{
    Com<ID3D12PipelineState> pso;
    explicit operator bool() const { return pso != nullptr; }
};

class Gpu
{
public:
    static std::shared_ptr<Gpu> get();     // the one for this process; empty if there is no usable graphics card
    static std::string lastError();
    ~Gpu();

    Buffer onCard (uint64_t bytes);        // fast, only the card can touch it; starts as zeroes
    Buffer toCard (uint64_t bytes);        // the processor writes, the card reads
    Buffer fromCard (uint64_t bytes);      // the card writes, the processor reads
    Kernel kernel (const void* code, size_t size);     // made once, then remembered: the driver can take seconds over a new one

    bool wide() const;                                // at least 32 threads side by side?
    bool testLose();                                  // for the checks: lose the card, as when the driver crashes
    std::string autopsy() const;                      // for the checks: why the card was lost
    bool lost() const { return dead.load() || FAILED (device->GetDeviceRemovedReason()); }

    Com<ID3D12Device> device;
    Com<ID3D12CommandQueue> sound, picture;
    Com<ID3D12RootSignature> layout;
    Com<ID3D12CommandSignature> sized;     // for jobs whose size is read from a buffer when they run
    std::wstring name;
    uint64_t memory = 0;
    double ticksPerMs = 1.0;               // the card's clock (sound queue)
    std::atomic<bool> dead { false };
    std::atomic<int> fails { 0 };          // counts everything the card refused (mostly: its memory is full). Look at it before and after making things
    static std::atomic<int>& testRefuse() { static std::atomic<int> n { 0 }; return n; }     // checks only: refuse the n-th piece of memory from now, once
    static void complain (const std::string&);             // what lastError() says from now on

    static constexpr int kUavs = 10, kSrvs = 5, kNumbers = 8;

private:
    std::map<const void*, Kernel> kernels; std::mutex kernelLock;
    Gpu() = default;
    bool open();
    Buffer make (uint64_t bytes, D3D12_HEAP_TYPE, D3D12_RESOURCE_FLAGS, D3D12_RESOURCE_STATES);
};

// what goes into a command list, with the shared layout already in mind
class Recorder
{
public:
    Recorder (ID3D12GraphicsCommandList* l, ID3D12CommandSignature* s) : list (l), sized (s) {}
    void use (const Kernel& k)                   { list->SetPipelineState (k.pso.Get()); }
    void settings (const Buffer& b, uint64_t offset = 0) { list->SetComputeRootConstantBufferView (0, b.at() + offset); }
    void number (int i, uint32_t v)              { list->SetComputeRoot32BitConstant (1, v, (UINT) i); }
    void write (int slot, const Buffer& b, uint64_t offset = 0) { list->SetComputeRootUnorderedAccessView ((UINT) (2 + slot), b.at() + offset); }
    void read (int slot, const Buffer& b, uint64_t offset = 0)  { list->SetComputeRootShaderResourceView ((UINT) (2 + Gpu::kUavs + slot), b.at() + offset); }
    void run (uint32_t x, uint32_t y = 1, uint32_t z = 1) { list->Dispatch (x, y, z); }
    void runFrom (const Buffer& b, uint64_t offset) { list->ExecuteIndirect (sized, 1, b.res.Get(), offset, nullptr, 0); }   // three numbers in a buffer say how big
    void wait()                                  // everything before must be finished before anything after starts
    {
        D3D12_RESOURCE_BARRIER b {};
        b.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
        list->ResourceBarrier (1, &b);
    }
    // the same wait, while two buffers trade places: one becomes read-only (cards read those faster), the other writable
    void trade (const Buffer& toRead, const Buffer& toWrite)
    {
        D3D12_RESOURCE_BARRIER b[2] {};
        for (auto& x : b) { x.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION; x.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES; }
        b[0].Transition.pResource = toRead.res.Get(); b[0].Transition.StateBefore = D3D12_RESOURCE_STATE_UNORDERED_ACCESS; b[0].Transition.StateAfter = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
        b[1].Transition.pResource = toWrite.res.Get(); b[1].Transition.StateBefore = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE; b[1].Transition.StateAfter = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        list->ResourceBarrier (2, b);
    }
    void toRead (const Buffer& x) { turn (x, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE); }
    void toSizes (const Buffer& x) { turn (x, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, (D3D12_RESOURCE_STATES) (D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE)); }    // runFrom() may use it, and kernels read it
    void fromSizes (const Buffer& x) { turn (x, (D3D12_RESOURCE_STATES) (D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE), D3D12_RESOURCE_STATE_UNORDERED_ACCESS); }
    void toWrite (const Buffer& x) { turn (x, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS); }
    void turn (const Buffer& x, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to)
    {
        D3D12_RESOURCE_BARRIER b {};
        b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION; b.Transition.pResource = x.res.Get(); b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        b.Transition.StateBefore = from; b.Transition.StateAfter = to;
        list->ResourceBarrier (1, &b);
    }
    void copy (const Buffer& to, uint64_t toAt, const Buffer& from, uint64_t fromAt, uint64_t bytes);
    void carry (const Buffer& to, uint64_t toAt, const Buffer& from, uint64_t fromAt, uint64_t bytes) { list->CopyBufferRegion (to.res.Get(), toAt, from.res.Get(), fromAt, bytes); }      // the same for what no kernel has touched yet in this job
    ID3D12GraphicsCommandList* list;
    ID3D12CommandSignature* sized;
};

// one job's times, all in milliseconds
struct Times
{
    double send = 0;       // what it cost the calling thread to hand the job over
    double queue = 0;      // waiting on the card before it started
    double run = 0;        // working on the card
    double round = 0;      // from handing over to finished, as the card's clock saw it
};

class Line
{
public:
    // `slots` jobs that can be under way at once. `in` and `out` are the bytes each job carries to and from the card.
    Line (std::shared_ptr<Gpu>, ID3D12CommandQueue*, int slots, uint64_t inBytes, uint64_t outBytes);
    ~Line();

    // write down what a job does, once per slot. The buffers handed over are that slot's own.
    void record (const std::function<void (Recorder&, int slot)>&);

    template <class T> T* in (int slot) const        { return reinterpret_cast<T*> (inBuf.as<uint8_t>() + inBytes * (uint64_t) slot); }
    template <class T> const T* out (int slot) const { return reinterpret_cast<const T*> (outBuf.as<uint8_t>() + outBytes * (uint64_t) slot); }
    uint64_t inAt (int slot) const  { return inBytes * (uint64_t) slot; }
    uint64_t outAt (int slot) const { return outBytes * (uint64_t) slot; }

    void send (int slot);                  // go
    bool done (int slot) const;            // finished?
    bool wait (int slot, double maxMs, bool spin = true);    // spin, then doze, until it is finished; false if it took longer
    void drain();                          // wait for everything under way
    bool lost() const { return gpu->lost(); }              // the card went away (a driver update, a crash): every wait "succeeds" from then on, with old numbers
    bool good() const { return whole; }    // false: something could not be made, so don't record or send
    Times times (int slot) const;          // only once it is done

    int slots() const { return (int) jobs.size(); }
    Buffer inBuf, outBuf;

private:
    struct Job { Com<ID3D12CommandAllocator> alloc; Com<ID3D12GraphicsCommandList> list; uint64_t ticket = 0; double sentAt = 0, sendMs = 0; };
    std::shared_ptr<Gpu> gpu;
    ID3D12CommandQueue* queue;
    std::vector<Job> jobs;
    uint64_t inBytes, outBytes;
    Com<ID3D12Fence> fence;
    uint64_t last = 0;
    Com<ID3D12QueryHeap> stamps;
    Buffer stampBuf;
    double gpuMs0 = 0, cpuMs0 = 0, perMs = 1;
    HANDLE bell = nullptr;
    bool whole = true;
    void calibrate();
};
} // namespace tf
#endif

#if defined (__aarch64__)
namespace tf { inline void breathe() { __asm__ __volatile__ ("yield"); } }       // while spinning: leaves something for others
#else
 #include <immintrin.h>
namespace tf { inline void breathe() { _mm_pause(); } }
#endif
