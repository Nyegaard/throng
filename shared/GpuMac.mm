// The Mac's side of Gpu.h (see GpuMac.h). Built with automatic reference counting
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Gpu.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <time.h>

#if ! __has_feature(objc_arc)
 #error "Build this with -fobjc-arc"
#endif

namespace tf
{
static std::string gError;
static std::mutex gLock;

static Held hold (id x) { return x == nil ? Held() : Held ((__bridge_retained void*) x, [] (void* p) { CFRelease (p); }); }
static id<MTLDevice> dev (const Gpu& g) { return (__bridge id<MTLDevice>) g.device.get(); }
static id<MTLBuffer> mem (const Buffer& b) { return (__bridge id<MTLBuffer>) b.res.get(); }
static id<MTLSharedEvent> bell (const Held& h) { return (__bridge id<MTLSharedEvent>) h.get(); }
static std::string words (NSError* e) { return e == nil ? "no reason given" : std::string (e.localizedDescription.UTF8String); }

double nowMs() { return (double) clock_gettime_nsec_np (CLOCK_UPTIME_RAW) * 1e-6; }       // the clock the chip's own times are in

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
std::string Gpu::autopsy() const { return lost() ? "the chip gave up" : "the chip is fine"; }

bool Gpu::open()
{
    @autoreleasepool
    {
        id<MTLDevice> d = MTLCreateSystemDefaultDevice();
        if (d == nil) { gError = "No graphics chip with Metal was found"; return false; }
        device = hold (d); name = d.name.UTF8String;
        id<MTLCommandQueue> s = [d newCommandQueue], p = [d newCommandQueue]; s.label = @"sound"; p.label = @"pictures";
        sound.it = hold (s); picture.it = hold (p);
        if (s == nil || p == nil) { gError = "The graphics chip would not open"; return false; }
        gError.clear(); return true;
    }
}

Buffer Gpu::make (uint64_t bytes, bool shared)
{
    @autoreleasepool
    {
        Buffer b; b.bytes = (std::max<uint64_t> (bytes, 256) + 255) & ~255ull;
        if (testRefuse() > 0 && --testRefuse() == 0) { ++fails; return {}; }
        id<MTLBuffer> m = [dev (*this) newBufferWithLength:b.bytes options:shared ? MTLResourceStorageModeShared : MTLResourceStorageModePrivate];
        if (m == nil) { ++fails; return {}; }
        if (shared) { b.map = m.contents; std::memset (b.map, 0, b.bytes); }
        else
        {
            id<MTLCommandBuffer> c = [(__bridge id<MTLCommandQueue>) picture.Get() commandBuffer]; id<MTLBlitCommandEncoder> e = [c blitCommandEncoder];
            [e fillBuffer:m range:NSMakeRange (0, b.bytes) value:0]; [e endEncoding]; [c commit]; [c waitUntilCompleted];
        }
        b.res = hold (m); return b;
    }
}

Buffer Gpu::onCard (uint64_t bytes)   { return make (bytes, false); }
Buffer Gpu::toCard (uint64_t bytes)   { return make (bytes, true); }
Buffer Gpu::fromCard (uint64_t bytes) { return make (bytes, true); }

// The text holds the same kernel once or several times, for groups of different sizes and the best one first. Each begins with "//threads x y z"
Kernel Gpu::kernel (const void* code, size_t size)
{
    std::lock_guard<std::mutex> l (kernelLock);
    auto& k = kernels[code];
    if (k) return k;
    const std::string all ((const char*) code, size); std::string why = "it holds nothing"; static const std::string mark = "//threads ";
    @autoreleasepool
    {
        for (size_t at = all.find (mark); at != std::string::npos;)
        {
            const size_t next = all.find (mark, at + 1); const std::string text = all.substr (at, next == std::string::npos ? next : next - at); at = next;
            unsigned x = 0, y = 0, z = 0; if (std::sscanf (text.c_str() + mark.size(), "%u %u %u", &x, &y, &z) != 3) continue;
            NSError* e = nil; MTLCompileOptions* o = [MTLCompileOptions new]; o.languageVersion = MTLLanguageVersion3_0;
            id<MTLLibrary> lib = [dev (*this) newLibraryWithSource:[[NSString alloc] initWithBytes:text.data() length:text.size() encoding:NSUTF8StringEncoding] options:o error:&e];
            if (lib == nil) { why = words (e); continue; }
            MTLComputePipelineDescriptor* d = [MTLComputePipelineDescriptor new]; d.computeFunction = [lib newFunctionWithName:@"main0"]; d.maxTotalThreadsPerThreadgroup = x * y * z; d.threadGroupSizeIsMultipleOfThreadExecutionWidth = YES;
            id<MTLComputePipelineState> p = [dev (*this) newComputePipelineStateWithDescriptor:d options:MTLPipelineOptionNone reflection:nil error:&e];
            if (p == nil) { why = words (e); continue; }
            if (p.maxTotalThreadsPerThreadgroup < x * y * z || p.threadExecutionWidth < 32) { why = "it takes " + std::to_string (p.maxTotalThreadsPerThreadgroup) + " threads, " + std::to_string (p.threadExecutionWidth) + " side by side"; continue; }
            k.group = { x, y, z }; k.pso = hold (p); return k;
        }
    }
    ++fails; std::fprintf (stderr, "a kernel was refused: %s\n", why.c_str()); return k;
}

//==============================================================================
Line::Line (std::shared_ptr<Gpu> g, void* q, int slots, uint64_t inB, uint64_t outB)
    : gpu (std::move (g)), jobs ((size_t) slots), said (std::make_shared<std::vector<Said>> ((size_t) slots)), inBytes ((std::max<uint64_t> (inB, 256) + 255) & ~255ull), outBytes ((std::max<uint64_t> (outB, 256) + 255) & ~255ull)
{
    @autoreleasepool
    {
        queue = hold ((__bridge id) q); event = hold ([dev (*gpu) newSharedEvent]);
        inBuf = gpu->toCard (inBytes * (uint64_t) slots); outBuf = gpu->fromCard (outBytes * (uint64_t) slots);
        if (event == nullptr) ++gpu->fails;
        whole = event != nullptr && inBuf && outBuf;
    }
}

Line::~Line() { drain(); }

void Line::record (const std::function<void (Recorder&, int)>& what)
{
    if (! whole) return;
    drain();
    for (int i = 0; i < (int) jobs.size(); ++i) { Recorder r; what (r, i); jobs[(size_t) i].steps = std::move (r.steps); jobs[(size_t) i].ticket = 0; }
}

void Line::send (int slot)
{
    @autoreleasepool
    {
        auto& j = jobs[(size_t) slot]; j.sentAt = nowMs(); const uint64_t ticket = ++last;
        id<MTLCommandBuffer> c = [(__bridge id<MTLCommandQueue>) queue.get() commandBuffer]; id<MTLComputeCommandEncoder> work = nil; id<MTLBlitCommandEncoder> move = nil;
        // what is in force just now, as a new encoder starts with nothing
        const Kernel* k = nullptr; std::array<const Step*, 20> bound {}; const Step* numbers = nullptr;
        const auto working = [&]
        {
            if (work != nil) return;
            if (move != nil) { [move endEncoding]; move = nil; }
            work = [c computeCommandEncoderWithDispatchType:MTLDispatchTypeConcurrent];
            if (k != nullptr) [work setComputePipelineState:(__bridge id<MTLComputePipelineState>) k->pso.get()];
            for (size_t i = 0; i < bound.size(); ++i) if (bound[i] != nullptr) [work setBuffer:mem (bound[i]->a) offset:bound[i]->at atIndex:i];
            if (numbers != nullptr) [work setBytes:numbers->numbers.data() length:sizeof (numbers->numbers) atIndex:1];
        };
        for (const auto& s : j.steps)
        {
            switch (s.what)
            {
                case Step::Use:     working(); k = &s.k; if (*k) [work setComputePipelineState:(__bridge id<MTLComputePipelineState>) k->pso.get()]; break;
                case Step::Bind:    working(); bound[s.slot] = &s; [work setBuffer:mem (s.a) offset:s.at atIndex:s.slot]; break;
                case Step::Numbers: working(); numbers = &s; [work setBytes:s.numbers.data() length:sizeof (s.numbers) atIndex:1]; break;
                case Step::Wait:    if (work != nil) [work memoryBarrierWithScope:MTLBarrierScopeBuffers]; break;
                case Step::Run:     if (k != nullptr && *k && s.size[0] * s.size[1] * s.size[2] > 0) { working(); [work dispatchThreadgroups:MTLSizeMake (s.size[0], s.size[1], s.size[2]) threadsPerThreadgroup:MTLSizeMake (k->group[0], k->group[1], k->group[2])]; } break;
                case Step::RunFrom: if (k != nullptr && *k) { working(); [work dispatchThreadgroupsWithIndirectBuffer:mem (s.a) indirectBufferOffset:s.at threadsPerThreadgroup:MTLSizeMake (k->group[0], k->group[1], k->group[2])]; } break;
                case Step::Copy:
                    if (work != nil) { [work endEncoding]; work = nil; }
                    if (move == nil) move = [c blitCommandEncoder];
                    [move copyFromBuffer:mem (s.b) sourceOffset:s.from toBuffer:mem (s.a) destinationOffset:s.at size:s.bytes]; break;
            }
        }
        if (work != nil) [work endEncoding];
        if (move != nil) [move endEncoding];
        id<MTLSharedEvent> e = bell (event); [c encodeSignalEvent:e value:ticket];
        const auto book = said; const std::weak_ptr<Gpu> card = gpu; const auto which = (size_t) slot;
        [c addCompletedHandler:^(id<MTLCommandBuffer> d)
        {
            auto& s = (*book)[which];
            if (d.status == MTLCommandBufferStatusError)
            {
                s.bad = ticket;
                if (auto g = card.lock()) { ++g->fails; if (d.error.code == MTLCommandBufferErrorAccessRevoked || d.error.code == MTLCommandBufferErrorDeviceRemoved || g->fails > 50) g->dead = true; }
                std::fprintf (stderr, "the graphics chip gave up on a job: %s\n", words (d.error).c_str());
                if (e.signaledValue < ticket) e.signaledValue = ticket;          // nobody should wait for something that never comes
            }
            s.start = d.GPUStartTime * 1000; s.end = d.GPUEndTime * 1000; s.ticket = ticket;
        }];
        [c commit]; j.ticket = ticket; j.sendMs = nowMs() - j.sentAt;
    }
}

bool Line::done (int slot) const { return bell (event).signaledValue >= jobs[(size_t) slot].ticket; }

bool Line::wait (int slot, double maxMs, bool spin)
{
    const auto ticket = jobs[(size_t) slot].ticket; if (ticket == 0) return true;
    const auto fine = [&] { return (*said)[(size_t) slot].bad != ticket; };
    @autoreleasepool
    {
        id<MTLSharedEvent> e = bell (event);
        if (e.signaledValue >= ticket) return fine();
        const double t0 = nowMs();
        // short waits by spinning (waking a sleeping thread costs more than most jobs take)
        while (spin && nowMs() - t0 < std::min (maxMs, 1.0))
        {
            for (int i = 0; i < 64; ++i) breathe();
            if (e.signaledValue >= ticket) return fine();
        }
        const double left = maxMs - (nowMs() - t0); if (left <= 0) return false;
        return [e waitUntilSignaledValue:ticket timeoutMS:(uint64_t) std::ceil (left)] && fine();
    }
}

void Line::drain()
{
    if (last == 0 || event == nullptr) return;
    @autoreleasepool { if (bell (event).signaledValue < last) [bell (event) waitUntilSignaledValue:last timeoutMS:4000]; }
}

Times Line::times (int slot) const
{
    const auto& j = jobs[(size_t) slot]; const auto& s = (*said)[(size_t) slot]; Times t; t.send = j.sendMs;
    // the bell rings a moment before the chip hands in its times
    if (s.ticket != j.ticket) for (const double t0 = nowMs(); s.ticket != j.ticket && nowMs() - t0 < 0.1;) breathe();
    if (s.ticket != j.ticket) { t.round = nowMs() - j.sentAt; t.run = std::max (0.0, s.end - s.start); return t; }          // still not: then as long as the one before
    t.queue = s.start - j.sentAt; t.run = s.end - s.start; t.round = s.end - j.sentAt; return t;
}
} // namespace tf
