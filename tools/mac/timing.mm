// How fast would Throng sing on this Mac? It replays what the plugin handed its graphics card on Windows (windows.tape: forty-four singers holding a chord, and
// sixteen singing a Sanctus), with the very same programs, turned into Metal by build.sh. So the times are those of real singing, and the sum of all voices
// can be held against what came out on Windows. There is no window and no sound: it prints, and leaves a text and a WAV beside itself. It sends nothing anywhere.
#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <Metal/Metal.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <mach-o/getsect.h>
#include <mach-o/ldsyms.h>
#include <mach/mach_time.h>
#include <memory>
#include <mutex>
#include <pthread.h>
#include <string>
#include <time.h>
#include <unistd.h>
#include <vector>
#include "../../throng/Throats.h"

static constexpr int kMost = 44, kLongest = 1024, kHeld = 128, kSlots = 8; static constexpr double kBudget = 256 / 48.0;       // ms: how long a chunk of sound lasts
static FILE* paper = nullptr;
__attribute__ ((format (printf, 1, 2))) static void say (const char* f, ...) { va_list a; va_start (a, f); vprintf (f, a); va_end (a); fflush (stdout); if (paper) { va_start (a, f); vfprintf (paper, f, a); va_end (a); fflush (paper); } }
static double nowMs() { return (double) clock_gettime_nsec_np (CLOCK_UPTIME_RAW) * 1e-6; }
static std::vector<uint8_t> section (const char* name) { unsigned long n = 0; const auto* p = getsectiondata (&_mh_execute_header, "__DATA", name, &n); return p ? std::vector<uint8_t> (p, p + n) : std::vector<uint8_t>(); }

struct Chunk { const uint8_t* steady; uint32_t plain, talkers; const uint8_t* who; };
struct Scene { std::string name; int steps = 0; std::vector<Chunk> chunks; const float* before = nullptr; };
static uint32_t word (const uint8_t* p, int k = 0) { uint32_t v; std::memcpy (&v, p + 4 * k, 4); return v; }
static std::vector<Scene> scenes (const std::vector<uint8_t>& tape)
{
    std::vector<Scene> all; const uint8_t* p = tape.data() + 8;
    for (uint32_t k = 0; k < word (tape.data(), 1); ++k)
    {
        Scene s; s.name = (const char*) p; const uint32_t n = word (p, 4); s.steps = (int) word (p, 5); p += 24;
        for (uint32_t i = 0; i < n; ++i) { const uint8_t* z = p + 64; s.chunks.push_back ({ p, word (z, 3), word (z, 6), p + 100 }); p += 100 + 256 * word (z, 1); }
        s.before = (const float*) p; p += (size_t) n * (size_t) s.steps * 4; all.push_back (s);
    }
    return all;
}

struct Kernels { int threads = 0; id<MTLComputePipelineState> sing = nil, talk = nil; };
struct Got { std::vector<double> run, round; std::vector<float> mix; int late = 0, asked = 0; bool broke = false; };          // asked: with the ones that were skipped because the chip was still busy, which count as late
static double part (std::vector<double> v, double at) { if (v.empty()) return 0; std::sort (v.begin(), v.end()); return v[std::min (v.size() - 1, (size_t) (at * (double) v.size()))]; }

struct Card
{
    id<MTLDevice> device; id<MTLCommandQueue> queue; id<MTLComputePipelineState> mouth;
    id<MTLBuffer> links, nodes, state, mouths, heard, folds; std::array<id<MTLBuffer>, kSlots> in, out;

    id<MTLComputePipelineState> kernel (const char* name, int threads)
    {
        const auto text = section (name); if (text.empty()) { say ("  %s is missing from this file\n", name); return nil; }
        NSError* e = nil; MTLCompileOptions* o = [MTLCompileOptions new]; o.languageVersion = MTLLanguageVersion3_0;
        id<MTLLibrary> l = [device newLibraryWithSource:[[NSString alloc] initWithBytes:text.data() length:text.size() encoding:NSUTF8StringEncoding] options:o error:&e];
        if (! l) { say ("  %s was refused: %s\n", name, e.localizedDescription.UTF8String); return nil; }
        MTLComputePipelineDescriptor* d = [MTLComputePipelineDescriptor new]; d.computeFunction = [l newFunctionWithName:@"main0"]; d.maxTotalThreadsPerThreadgroup = (NSUInteger) threads; d.threadGroupSizeIsMultipleOfThreadExecutionWidth = YES;
        id<MTLComputePipelineState> p = [device newComputePipelineStateWithDescriptor:d options:MTLPipelineOptionNone reflection:nil error:&e];
        if (! p) { say ("  %s does not fit: %s\n", name, e.localizedDescription.UTF8String); return nil; }
        if ((int) p.maxTotalThreadsPerThreadgroup < threads || p.threadExecutionWidth < 32) { say ("  %s does not fit: it needs %d threads, 32 side by side, and gets %d and %d\n", name, threads, (int) p.maxTotalThreadsPerThreadgroup, (int) p.threadExecutionWidth); return nil; }
        return p;
    }

    void carry (const std::vector<tg::Person>& people)          // the same order as Engine::carry
    {
        std::vector<uint8_t> a, b; const auto add = [] (std::vector<uint8_t>& to, const void* p, size_t n) { const auto* q = (const uint8_t*) p; to.insert (to.end(), q, q + n); };
        for (auto& p : people) { add (a, p.links.data(), p.links.size() * 2); add (a, p.gates.data(), p.gates.size() * 4); add (a, p.nose.data(), p.nose.size() * 4); add (b, p.doors.data(), p.doors.size() * 2); }
        const auto own = [&] (size_t n) { return [device newBufferWithLength:n options:MTLResourceStorageModePrivate]; }; const auto both = [&] (size_t n) { return [device newBufferWithLength:n options:MTLResourceStorageModeShared]; };
        links = own (a.size()); nodes = own (b.size()); state = own (kMost * 5 * tg::kRoom * 4); mouths = own (kMost * 3 * tg::kRoom * 20); heard = own (kMost * kLongest * 4); folds = own (kMost * kHeld * 4);
        for (auto& x : in) x = both (256 + kMost * 256); for (auto& x : out) x = both (kMost * kLongest * 4);
        id<MTLBuffer> boat = [device newBufferWithBytes:a.data() length:a.size() options:MTLResourceStorageModeShared], boat2 = [device newBufferWithBytes:b.data() length:b.size() options:MTLResourceStorageModeShared];
        id<MTLCommandBuffer> c = [queue commandBuffer]; id<MTLBlitCommandEncoder> e = [c blitCommandEncoder]; [e copyFromBuffer:boat sourceOffset:0 toBuffer:links destinationOffset:0 size:a.size()]; [e copyFromBuffer:boat2 sourceOffset:0 toBuffer:nodes destinationOffset:0 size:b.size()]; [e endEncoding]; [c commit]; [c waitUntilCompleted];
    }

    // the first `most` singers of a chunk
    id<MTLCommandBuffer> write (const Chunk& x, const Kernels& k, int slot, int most)
    {
        const uint32_t plain = std::min (x.plain, (uint32_t) most), talk = std::min (x.talkers, (uint32_t) most - plain), n = plain + talk;
        auto* to = (uint8_t*) in[(size_t) slot].contents; std::memcpy (to, x.steady, 64); std::memcpy (to + 48, &plain, 4); std::memcpy (to + 256, x.who, plain * 256); std::memcpy (to + 256 + plain * 256, x.who + x.plain * 256, talk * 256);
        id<MTLCommandBuffer> c = [queue commandBuffer]; id<MTLComputeCommandEncoder> e = [c computeCommandEncoderWithDispatchType:MTLDispatchTypeConcurrent];
        [e setBuffer:in[(size_t) slot] offset:0 atIndex:0]; [e setBuffer:in[(size_t) slot] offset:256 atIndex:5];
        [e setComputePipelineState:mouth]; [e setBuffer:nodes offset:0 atIndex:4]; [e setBuffer:mouths offset:0 atIndex:13]; [e dispatchThreadgroups:MTLSizeMake (tg::kRoom / 64, n, 1) threadsPerThreadgroup:MTLSizeMake (64, 1, 1)];
        [e memoryBarrierWithScope:MTLBarrierScopeBuffers];
        [e setBuffer:links offset:0 atIndex:4]; [e setBuffer:mouths offset:0 atIndex:6]; [e setBuffer:state offset:0 atIndex:10]; [e setBuffer:heard offset:0 atIndex:11]; [e setBuffer:folds offset:0 atIndex:12];
        if (plain) { [e setComputePipelineState:k.sing]; [e dispatchThreadgroups:MTLSizeMake (plain, 1, 1) threadsPerThreadgroup:MTLSizeMake ((NSUInteger) k.threads, 1, 1)]; }
        if (talk) { [e setComputePipelineState:k.talk]; [e dispatchThreadgroups:MTLSizeMake (talk, 1, 1) threadsPerThreadgroup:MTLSizeMake ((NSUInteger) k.threads, 1, 1)]; }
        [e endEncoding]; id<MTLBlitCommandEncoder> b = [c blitCommandEncoder]; [b copyFromBuffer:heard sourceOffset:0 toBuffer:out[(size_t) slot] destinationOffset:0 size:heard.length]; [b endEncoding]; return c;
    }

    // live: a chunk every 5.33 ms, whether the last one is done or not, as when it is played. Otherwise one after the other, as fast as it goes
    Got sing (const Scene& s, const Kernels& k, int most, int count, bool live)
    {
        Got g; std::mutex lock; Got* const gp = &g; std::mutex* const lp = &lock; auto busy = std::make_shared<std::array<std::atomic<bool>, kSlots>>(); for (auto& b : *busy) b = false; g.asked = count = std::min (count, (int) s.chunks.size());
        @autoreleasepool { id<MTLCommandBuffer> c = [queue commandBuffer]; id<MTLBlitCommandEncoder> e = [c blitCommandEncoder]; for (id<MTLBuffer> b : { state, mouths, heard, folds }) [e fillBuffer:b range:NSMakeRange (0, b.length) value:0]; [e endEncoding]; [c commit]; [c waitUntilCompleted]; }
        mach_timebase_info_data_t tb; mach_timebase_info (&tb); const double t0 = nowMs() + 20; id<MTLCommandBuffer> last = nil;
        for (int i = 0; i < count && ! g.broke; ++i) @autoreleasepool
        {
            const int slot = i % kSlots; const auto& x = s.chunks[(size_t) i];
            if (live) { mach_wait_until ((uint64_t) ((t0 + i * kBudget) * 1e6 * tb.denom / tb.numer)); if ((*busy)[(size_t) slot]) { std::lock_guard<std::mutex> l (lock); ++g.late; continue; } }
            const double sent = nowMs(); id<MTLCommandBuffer> c = write (x, k, slot, most); (*busy)[(size_t) slot] = true;
            [c addCompletedHandler:^(id<MTLCommandBuffer> d) { const double round = nowMs() - sent; std::lock_guard<std::mutex> l (*lp); if (d.status == MTLCommandBufferStatusError) { if (! gp->broke) say ("  the graphics chip gave up: %s\n", d.error.localizedDescription.UTF8String); gp->broke = true; } gp->run.push_back ((d.GPUEndTime - d.GPUStartTime) * 1000); gp->round.push_back (round); if (round > 2 * kBudget) ++gp->late; (*busy)[(size_t) slot] = false; }];
            [c commit]; last = c;
            if (! live)
            {
                [c waitUntilCompleted]; const auto* a = (const float*) out[(size_t) slot].contents; const auto at = g.mix.size(); g.mix.resize (at + (size_t) s.steps); const auto n = std::min ((int) (x.plain + x.talkers), most);
                for (int j = 0; j < n; ++j) { const auto* h = a + (size_t) word (x.who, 64 * j) * kLongest; for (int t = 0; t < s.steps; ++t) g.mix[at + (size_t) t] += h[t]; }
            }
        }
        [last waitUntilCompleted]; for (auto& b : *busy) while (b) usleep (200);
        std::lock_guard<std::mutex> l (lock); return g;
    }
};

// 1: the same sound. And how much louder, in dB
static std::pair<double, double> alike (const std::vector<float>& a, const float* b) { double x = 0, y = 0, z = 0; for (size_t i = 0; i < a.size(); ++i) { x += a[i] * (double) b[i]; y += a[i] * (double) a[i]; z += b[i] * (double) b[i]; } return { x / std::sqrt (y * z + 1e-30), 10 * std::log10 ((y + 1e-30) / (z + 1e-30)) }; }

static void wav (const std::string& path, const std::vector<float>& x)           // every third step is a sample, after a filter
{
    constexpr int h = 48; std::array<double, 2 * h + 1> f; double all = 0; for (int k = -h; k <= h; ++k) { const double u = 2 * 0.145 * k * M_PI; all += f[(size_t) (k + h)] = (k ? std::sin (u) / u : 1) * (0.42 + 0.5 * std::cos (M_PI * k / (h + 1)) + 0.08 * std::cos (2 * M_PI * k / (h + 1))); }
    std::vector<float> y; float top = 1e-9f; for (int i = 0; i + 2 < (int) x.size(); i += 3) { double v = 0; for (int k = -h; k <= h; ++k) if (i + k >= 0 && i + k < (int) x.size()) v += f[(size_t) (k + h)] * x[(size_t) (i + k)]; y.push_back ((float) (v / all)); top = std::max (top, std::abs (y.back())); }
    FILE* o = fopen (path.c_str(), "wb"); if (! o) return; const uint32_t n = (uint32_t) y.size() * 2, h32[] { 0x46464952, n + 36, 0x45564157, 0x20746d66, 16, 0x00010001, 48000, 96000, 0x00100002, 0x61746164, n }; fwrite (h32, 4, 11, o); for (float v : y) { const auto s = (int16_t) std::lround (v / top * 28000); fwrite (&s, 2, 1, o); } fclose (o);
}

int main (int argc, const char** argv)
{
    @autoreleasepool
    {
        const std::string here = [[[NSBundle mainBundle].executablePath stringByDeletingLastPathComponent] UTF8String]; paper = fopen ((here + "/throng-timing.txt").c_str(), "w"); pthread_set_qos_class_self_np (QOS_CLASS_USER_INTERACTIVE, 0);
        Card card; card.device = MTLCreateSystemDefaultDevice(); if (! card.device) { say ("No graphics chip with Metal was found\n"); return 1; }
        int cores = 0; if (const io_service_t s = IOServiceGetMatchingService (0, IOServiceMatching ("AGXAccelerator"))) { if (const CFTypeRef n = IORegistryEntrySearchCFProperty (s, kIOServicePlane, CFSTR ("gpu-core-count"), nullptr, kIORegistryIterateRecursively)) { if (CFGetTypeID (n) == CFNumberGetTypeID()) CFNumberGetValue ((CFNumberRef) n, kCFNumberIntType, &cores); CFRelease (n); } IOObjectRelease (s); }
        say ("Throng, how fast would it sing here?\n%s, %d graphics cores, macOS %s\n\n", card.device.name.UTF8String, cores, NSProcessInfo.processInfo.operatingSystemVersionString.UTF8String);
        const auto tape = section ("__tape"), throats = section ("__throats"); std::vector<tg::Person> people; if (tape.size() < 8 || ! tg::read (throats.data(), throats.size(), people)) { say ("This file is damaged\n"); return 1; } const auto all = scenes (tape);
        card.queue = [card.device newCommandQueue]; card.carry (people);
        say ("Getting the programs ready (this can take a minute the first time)\n"); const double t0 = nowMs(); card.mouth = card.kernel ("__mouth", 64); if (! card.mouth) return 1; std::vector<Kernels> ways;
        for (int t : { 1024, 512, 256 }) { Kernels k; k.threads = t; k.sing = card.kernel (("__sing" + std::to_string (t)).c_str(), t); k.talk = card.kernel (("__talk" + std::to_string (t)).c_str(), t); if (k.sing || k.talk) ways.push_back (k); }
        say ("  %.1f s\n\n", (nowMs() - t0) / 1000);

        // everything, as fast as it goes, with more or fewer threads for one singer. Does it sound like Windows?
        bool same = true; std::array<Kernels, 2> best; std::array<double, 2> least { 1e9, 1e9 };
        for (size_t w = 0; w < all.size(); ++w)
        {
            const auto& s = all[w]; const int n = (int) (s.chunks[0].plain + s.chunks[0].talkers); say ("%s: %d singers, %.1f s of sound\n", w ? "Words" : "Vowels", n, (double) s.chunks.size() * kBudget / 1000);
            for (auto& k : ways)
            {
                if (! (w ? k.talk : k.sing)) continue; const auto g = card.sing (s, k, kMost, 1 << 20, false); if (g.broke || g.mix.empty()) { same = false; continue; } const auto [like, dB] = alike (g.mix, s.before); const double m = part (g.run, 0.5);
                const bool ok = like > 0.98 && std::abs (dB) < 0.5; say ("  %4d threads a singer: %6.2f ms of every %.2f, 1 in 100 over %.2f.   Against Windows: %.4f alike, %+.2f dB%s\n", k.threads, m, kBudget, part (g.run, 0.99), like, dB, ok ? "" : "   NOT THE SAME"); same = same && ok;
                if (m < least[w] && (ok || ! best[w].threads)) { least[w] = m; best[w] = k; } if (w && k.threads == best[w].threads) wav (here + "/sanctus-on-this-mac.wav", g.mix);
            }
        }
        // as it would be played: a chunk every 5.33 ms. A chip with little to do slows down to save power, so this can take longer than flat out
        const bool quick = argc > 1 && std::string (argv[1]) == "quick"; say ("\nThe fastest way, played live. A chunk has %.2f ms, and is late if it is not back after twice that\n", kBudget);
        for (size_t w = 0; w < all.size(); ++w)
        {
            const auto& k = best[w]; if (! k.threads) { say ("  %s: not possible\n", w ? "words" : "vowels"); continue; } say ("  %s   flat out: middle    live: middle   1 in 100   there and back   late\n", w ? "words " : "vowels");
            for (int n : w ? std::vector<int> { 1, 4, 8, 12, 16 } : std::vector<int> { 1, 4, 8, 12, 16, 20, 24, 32, 40, 44 })
            {
                const auto a = card.sing (all[w], k, n, quick ? 40 : 200, false), b = card.sing (all[w], k, n, quick ? 60 : 375, true); if (a.broke || b.broke) continue;
                say ("  %2d singers %10.2f ms %11.2f ms %7.2f ms %11.2f ms %4d of %d\n", n, part (a.run, 0.5), part (b.run, 0.5), part (b.run, 0.99), part (b.round, 0.5), b.late, b.asked);
            }
        }
        say ("\nFor comparison, an RTX 4070 on Windows, flat out: 0.95 ms for 44 singers on vowels, 3.07 ms for 16 with words.\n%s\nPlease send back throng-timing.txt, which lies beside this program. sanctus-on-this-mac.wav is what it sang (no room, no polish).\n", same ? "It sings the same here as on Windows." : "Something here is not the same as on Windows.");
        return same ? 0 : 2;
    }
}
