#include "Gpu.h"
#include <d3d12sdklayers.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

#pragma comment (lib, "d3d12.lib")
#pragma comment (lib, "dxgi.lib")
#pragma comment (lib, "dxguid.lib")

namespace tf
{
static std::string gError;
static std::mutex gLock;

double nowMs()
{
    static const double perMs = [] { LARGE_INTEGER f; QueryPerformanceFrequency (&f); return (double) f.QuadPart / 1000.0; }();
    LARGE_INTEGER t; QueryPerformanceCounter (&t);
    return (double) t.QuadPart / perMs;
}

void Gpu::complain (const std::string& what) { std::lock_guard<std::mutex> l (gLock); gError = what; }
std::string Gpu::lastError() { std::lock_guard<std::mutex> l (gLock); return gError; }

std::shared_ptr<Gpu> Gpu::get()
{
    static std::weak_ptr<Gpu> shared;
    std::lock_guard<std::mutex> l (gLock);
    if (auto g = shared.lock()) if (! g->lost()) return g;
    std::shared_ptr<Gpu> g (new Gpu());
    if (! g->open()) return {};
    shared = g;
    return g;
}

Gpu::~Gpu() = default;

bool Gpu::wide() const { D3D12_FEATURE_DATA_D3D12_OPTIONS1 can {}; return SUCCEEDED (device->CheckFeatureSupport (D3D12_FEATURE_D3D12_OPTIONS1, &can, sizeof (can))) && can.WaveOps && can.WaveLaneCountMin >= 32; }
bool Gpu::testLose() { Com<ID3D12Device5> d; if (FAILED (device.As (&d))) return false; d->RemoveDevice(); return true; }

std::string Gpu::autopsy() const
{
    char t[400]; const HRESULT why = device->GetDeviceRemovedReason(); if (SUCCEEDED (why)) return "the card is fine"; std::snprintf (t, sizeof (t), "the card is gone: 0x%08x\n", (unsigned) why); std::string s = t;
    Com<ID3D12DeviceRemovedExtendedData> d; if (FAILED (device.As (&d))) return s; D3D12_DRED_AUTO_BREADCRUMBS_OUTPUT b {}; D3D12_DRED_PAGE_FAULT_OUTPUT f {};
    if (SUCCEEDED (d->GetPageFaultAllocationOutput (&f))) { std::snprintf (t, sizeof (t), "reached for memory at 0x%llx\n", (unsigned long long) f.PageFaultVA); s += t; }
    if (SUCCEEDED (d->GetAutoBreadcrumbsOutput (&b))) for (auto* n = b.pHeadAutoBreadcrumbNode; n != nullptr; n = n->pNext) { const UINT at = n->pLastBreadcrumbValue ? *n->pLastBreadcrumbValue : 0; if (at == 0 || at >= n->BreadcrumbCount) continue; std::snprintf (t, sizeof (t), "stopped at step %u of %u:", at, n->BreadcrumbCount); s += t; for (UINT i = 0; i < n->BreadcrumbCount; ++i) { std::snprintf (t, sizeof (t), " %s%d", i == at ? ">" : "", (int) n->pCommandHistory[i]); s += t; } s += "\n"; }
    return s;
}

bool Gpu::open()
{
    // THRONG_DEBUG=1: let DirectX check every call and print what it dislikes (needs Windows' "Graphics Tools")
    const bool strict = GetEnvironmentVariableA ("THRONG_DEBUG", nullptr, 0) > 0;
    if (strict) { Com<ID3D12Debug> dbg; if (SUCCEEDED (D3D12GetDebugInterface (IID_PPV_ARGS (&dbg)))) dbg->EnableDebugLayer(); else fprintf (stderr, "no debug layer on this computer\n"); }
    // THRONG_AUTOPSY=1: have the driver write down what it was doing, so that autopsy() can say why the card was lost
    if (GetEnvironmentVariableA ("THRONG_AUTOPSY", nullptr, 0) > 0) { Com<ID3D12DeviceRemovedExtendedDataSettings> d; if (SUCCEEDED (D3D12GetDebugInterface (IID_PPV_ARGS (&d)))) { d->SetAutoBreadcrumbsEnablement (D3D12_DRED_ENABLEMENT_FORCED_ON); d->SetPageFaultEnablement (D3D12_DRED_ENABLEMENT_FORCED_ON); } }
    Com<IDXGIFactory6> factory;
    if (FAILED (CreateDXGIFactory2 (0, IID_PPV_ARGS (&factory)))) { gError = "DirectX could not be started"; return false; }

    Com<IDXGIAdapter1> adapter; bool refused = false;
    for (UINT i = 0; factory->EnumAdapterByGpuPreference (i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS (&adapter)) != DXGI_ERROR_NOT_FOUND; ++i)
    {
        DXGI_ADAPTER_DESC1 d {};
        adapter->GetDesc1 (&d);
        if (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) continue;
        if (SUCCEEDED (D3D12CreateDevice (adapter.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS (&device)))) { name = d.Description; memory = d.DedicatedVideoMemory; break; }
        refused = true;
    }
    if (device == nullptr) { gError = refused ? "The graphics card would not open. It may be too old, or Windows keeps this program away from it after the driver was restarted: then restart the program" : "No graphics card with DirectX 12 was found"; return false; }
    // there is one device per card and process: after a crash the old one comes back until everybody has let go of it
    if (FAILED (device->GetDeviceRemovedReason())) { gError = "The graphics driver was restarted. Close the windows of these plugins and start playback again"; return false; }

    if (strict)
    {
        Com<ID3D12InfoQueue1> talk; DWORD cookie = 0;
        if (SUCCEEDED (device.As (&talk))) talk->RegisterMessageCallback ([] (D3D12_MESSAGE_CATEGORY, D3D12_MESSAGE_SEVERITY v, D3D12_MESSAGE_ID, LPCSTR text, void*) { static std::atomic<int> n { 0 }; if (v <= D3D12_MESSAGE_SEVERITY_WARNING && ++n < 12) fprintf (stderr, "DirectX: %s\n", text); }, D3D12_MESSAGE_CALLBACK_FLAG_NONE, nullptr, &cookie);
    }

    D3D12_FEATURE_DATA_SHADER_MODEL sm { D3D_SHADER_MODEL_6_0 };
    if (FAILED (device->CheckFeatureSupport (D3D12_FEATURE_SHADER_MODEL, &sm, sizeof (sm))) || sm.HighestShaderModel < D3D_SHADER_MODEL_6_0)
    { gError = "This graphics card is too old (needs shader model 6)"; return false; }

    D3D12_COMMAND_QUEUE_DESC q {};
    q.Type = D3D12_COMMAND_LIST_TYPE_COMPUTE;
    q.Priority = D3D12_COMMAND_QUEUE_PRIORITY_HIGH;
    if (FAILED (device->CreateCommandQueue (&q, IID_PPV_ARGS (&sound)))) { gError = "No compute queue for sound"; return false; }
    // measured: pictures on a second compute queue hold sound up more than pictures on the drawing queue do
    q.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    q.Priority = D3D12_COMMAND_QUEUE_PRIORITY_NORMAL;
    if (FAILED (device->CreateCommandQueue (&q, IID_PPV_ARGS (&picture)))) { gError = "No queue for pictures"; return false; }

    UINT64 f = 0;
    sound->GetTimestampFrequency (&f);
    ticksPerMs = (double) f / 1000.0;

    // the one layout every kernel uses: buffers go straight in, no descriptor heaps to look after
    std::vector<D3D12_ROOT_PARAMETER> p;
    auto add = [&] (D3D12_ROOT_PARAMETER_TYPE type, UINT reg)
    {
        D3D12_ROOT_PARAMETER r {};
        r.ParameterType = type;
        r.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
        if (type == D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS) { r.Constants.ShaderRegister = reg; r.Constants.Num32BitValues = kNumbers; }
        else r.Descriptor.ShaderRegister = reg;
        p.push_back (r);
    };
    add (D3D12_ROOT_PARAMETER_TYPE_CBV, 0);
    add (D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS, 1);
    for (UINT i = 0; i < (UINT) kUavs; ++i) add (D3D12_ROOT_PARAMETER_TYPE_UAV, i);
    for (UINT i = 0; i < (UINT) kSrvs; ++i) add (D3D12_ROOT_PARAMETER_TYPE_SRV, i);
    D3D12_ROOT_SIGNATURE_DESC rs {};
    rs.NumParameters = (UINT) p.size();
    rs.pParameters = p.data();
    Com<ID3DBlob> blob, err;
    if (FAILED (D3D12SerializeRootSignature (&rs, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &err))
        || FAILED (device->CreateRootSignature (0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS (&layout))))
    { gError = "The kernel layout was refused"; return false; }

    D3D12_INDIRECT_ARGUMENT_DESC arg {};
    arg.Type = D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH;
    D3D12_COMMAND_SIGNATURE_DESC cs {};
    cs.ByteStride = 12; cs.NumArgumentDescs = 1; cs.pArgumentDescs = &arg;
    if (FAILED (device->CreateCommandSignature (&cs, nullptr, IID_PPV_ARGS (&sized)))) { gError = "Jobs of varying size were refused"; return false; }

    gError.clear();
    return true;
}

Buffer Gpu::make (uint64_t bytes, D3D12_HEAP_TYPE type, D3D12_RESOURCE_FLAGS flags, D3D12_RESOURCE_STATES state)
{
    Buffer b;
    b.bytes = (std::max<uint64_t> (bytes, 256) + 255) & ~255ull;
    D3D12_HEAP_PROPERTIES h {};
    h.Type = type;
    D3D12_RESOURCE_DESC d {};
    d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    d.Width = b.bytes; d.Height = 1; d.DepthOrArraySize = 1; d.MipLevels = 1;
    d.SampleDesc.Count = 1;
    d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    d.Flags = flags;
    if (testRefuse() > 0 && --testRefuse() == 0) { ++fails; return {}; }
    if (FAILED (device->CreateCommittedResource (&h, D3D12_HEAP_FLAG_NONE, &d, state, nullptr, IID_PPV_ARGS (&b.res)))) { ++fails; return {}; }
    if (type != D3D12_HEAP_TYPE_DEFAULT && FAILED (b.res->Map (0, nullptr, &b.map))) { ++fails; return {}; }
    return b;
}

Buffer Gpu::onCard (uint64_t bytes)   { return make (bytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON); }
Buffer Gpu::toCard (uint64_t bytes)   { return make (bytes, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_GENERIC_READ); }
Buffer Gpu::fromCard (uint64_t bytes) { return make (bytes, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST); }

Kernel Gpu::kernel (const void* code, size_t size)
{
    std::lock_guard<std::mutex> l (kernelLock);
    auto& k = kernels[code];
    if (k) return k;
    D3D12_COMPUTE_PIPELINE_STATE_DESC d {};
    d.pRootSignature = layout.Get();
    d.CS = { code, size };
    if (FAILED (device->CreateComputePipelineState (&d, IID_PPV_ARGS (&k.pso)))) { ++fails; fprintf (stderr, "a kernel was refused\n"); }
    return k;
}

void Recorder::copy (const Buffer& to, uint64_t toAt, const Buffer& from, uint64_t fromAt, uint64_t bytes)
{
    // card memory rests in the "kernels may write" state; step out of it for the copy and back again
    D3D12_RESOURCE_BARRIER b[2] {};
    UINT n = 0;
    auto step = [&] (const Buffer& x, D3D12_RESOURCE_STATES during, bool back)
    {
        if (x.map != nullptr) return;
        auto& r = b[n++];
        r = {};
        r.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        r.Transition.pResource = x.res.Get();
        r.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        r.Transition.StateBefore = back ? during : D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        r.Transition.StateAfter = back ? D3D12_RESOURCE_STATE_UNORDERED_ACCESS : during;
    };
    step (to, D3D12_RESOURCE_STATE_COPY_DEST, false);
    step (from, D3D12_RESOURCE_STATE_COPY_SOURCE, false);
    if (n) list->ResourceBarrier (n, b);
    list->CopyBufferRegion (to.res.Get(), toAt, from.res.Get(), fromAt, bytes);
    n = 0;
    step (to, D3D12_RESOURCE_STATE_COPY_DEST, true);
    step (from, D3D12_RESOURCE_STATE_COPY_SOURCE, true);
    if (n) list->ResourceBarrier (n, b);
}

//==============================================================================
Line::Line (std::shared_ptr<Gpu> g, ID3D12CommandQueue* q, int slots, uint64_t inB, uint64_t outB)
    : gpu (std::move (g)), queue (q), jobs ((size_t) slots), inBytes ((std::max<uint64_t> (inB, 256) + 255) & ~255ull), outBytes ((std::max<uint64_t> (outB, 256) + 255) & ~255ull)
{
    auto* dev = gpu->device.Get();
    auto must = [this] (HRESULT r) { if (FAILED (r)) { if (whole) ++gpu->fails; whole = false; } return whole; };
    inBuf = gpu->toCard (inBytes * (uint64_t) slots);
    outBuf = gpu->fromCard (outBytes * (uint64_t) slots);
    must (dev->CreateFence (0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS (&fence)));
    D3D12_QUERY_HEAP_DESC qh {};
    qh.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
    qh.Count = (UINT) slots * 2;
    must (dev->CreateQueryHeap (&qh, IID_PPV_ARGS (&stamps)));
    stampBuf = gpu->fromCard ((uint64_t) slots * 16);
    whole = whole && inBuf && outBuf && stampBuf;
    const auto type = queue->GetDesc().Type;
    for (auto& j : jobs)
    {
        if (! whole || ! must (dev->CreateCommandAllocator (type, IID_PPV_ARGS (&j.alloc))) || ! must (dev->CreateCommandList (0, type, j.alloc.Get(), nullptr, IID_PPV_ARGS (&j.list)))) break;
        j.list->Close();
    }
    bell = CreateEventW (nullptr, FALSE, FALSE, nullptr);
    UINT64 f = 1;
    queue->GetTimestampFrequency (&f);
    perMs = (double) f / 1000.0;
    calibrate();
}

Line::~Line()
{
    drain();
    if (bell != nullptr) CloseHandle (bell);
}

void Line::calibrate()
{
    UINT64 g = 0, c = 0;
    if (FAILED (queue->GetClockCalibration (&g, &c))) return;
    LARGE_INTEGER f; QueryPerformanceFrequency (&f);
    gpuMs0 = (double) g / perMs;
    cpuMs0 = (double) c / ((double) f.QuadPart / 1000.0);
}

void Line::record (const std::function<void (Recorder&, int)>& what)
{
    if (! whole) return;
    drain();
    for (int i = 0; i < (int) jobs.size(); ++i)
    {
        auto& j = jobs[(size_t) i];
        j.alloc->Reset();
        j.list->Reset (j.alloc.Get(), nullptr);
        j.list->SetComputeRootSignature (gpu->layout.Get());
        j.list->EndQuery (stamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, (UINT) i * 2);
        Recorder r (j.list.Get(), gpu->sized.Get());
        what (r, i);
        j.list->EndQuery (stamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, (UINT) i * 2 + 1);
        j.list->ResolveQueryData (stamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, (UINT) i * 2, 2, stampBuf.res.Get(), (UINT64) i * 16);
        if (FAILED (j.list->Close())) gpu->dead = true;
        j.ticket = 0;
    }
}

void Line::send (int slot)
{
    auto& j = jobs[(size_t) slot];
    j.sentAt = nowMs();
    ID3D12CommandList* l[] = { j.list.Get() };
    queue->ExecuteCommandLists (1, l);
    j.ticket = ++last;
    queue->Signal (fence.Get(), j.ticket);
    j.sendMs = nowMs() - j.sentAt;
}

bool Line::done (int slot) const { return fence->GetCompletedValue() >= jobs[(size_t) slot].ticket; }

bool Line::wait (int slot, double maxMs, bool spin)
{
    const auto ticket = jobs[(size_t) slot].ticket;
    if (fence->GetCompletedValue() >= ticket) return true;
    const double t0 = nowMs();
    // short waits by spinning (waking a sleeping thread costs more than most jobs take)
    while (spin && nowMs() - t0 < std::min (maxMs, 1.0))
    {
        for (int i = 0; i < 32; ++i) breathe();
        if (fence->GetCompletedValue() >= ticket) return true;
    }
    const double left = maxMs - (nowMs() - t0);
    if (left <= 0) return false;
    ResetEvent (bell);
    fence->SetEventOnCompletion (ticket, bell);
    WaitForSingleObject (bell, (DWORD) std::ceil (left));
    return fence->GetCompletedValue() >= ticket;
}

void Line::drain()
{
    if (last == 0 || gpu->lost()) return;
    if (fence->GetCompletedValue() >= last) return;
    ResetEvent (bell);
    fence->SetEventOnCompletion (last, bell);
    WaitForSingleObject (bell, 4000);
}

Times Line::times (int slot) const
{
    const auto& j = jobs[(size_t) slot];
    const auto* s = stampBuf.as<const uint64_t>() + slot * 2;
    Times t;
    t.send = j.sendMs;
    const double a = (double) s[0] / perMs - gpuMs0 + cpuMs0, b = (double) s[1] / perMs - gpuMs0 + cpuMs0;
    t.queue = a - j.sentAt;
    t.run = b - a;
    t.round = b - j.sentAt;
    return t;
}
} // namespace tf
