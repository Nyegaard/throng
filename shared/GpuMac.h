#pragma once
// The graphics chip of a Mac, by way of Metal. It has the same parts as Gpu.h, which includes this on a Mac, so nothing else
// has to know which of the two it is talking to. What differs:
//  - Metal has no jobs that are written down once and sent many times. So a Recorder keeps a list of steps, and every send() goes through it
//  - a kernel is not one compiled program but one or more texts (tools/mac/metal.sh makes them from the same .hlsl). The first that fits the chip is taken
//  - both sides share all memory, but what only the chip touches is still kept apart, as that is faster
#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace tf
{
double nowMs();   // a steady clock in milliseconds

using Held = std::shared_ptr<void>;       // something of Apple's, let go of when nobody needs it any more

struct Buffer
{
    Held res;
    uint64_t bytes = 0;
    void* map = nullptr;              // only for memory the processor can see
    template <class T> T* as() const { return static_cast<T*> (map); }
    explicit operator bool() const { return res != nullptr; }
};

struct Kernel
{
    Held pso;
    std::array<uint32_t, 3> group {};      // threads in a group
    explicit operator bool() const { return pso != nullptr; }
};

struct Queue { Held it; void* Get() const { return it.get(); } };

class Gpu
{
public:
    static std::shared_ptr<Gpu> get();     // the one for this process; empty if there is no usable graphics chip
    static std::string lastError();
    ~Gpu();

    Buffer onCard (uint64_t bytes);        // only the chip can touch it; starts as zeroes
    Buffer toCard (uint64_t bytes);        // the processor writes, the chip reads
    Buffer fromCard (uint64_t bytes);      // the chip writes, the processor reads
    Kernel kernel (const void* code, size_t size);     // made once, then remembered: the first time ever takes a second or so

    bool wide() const { return true; }     // at least 32 threads side by side: all of Apple's chips. kernel() looks at it once more
    std::string autopsy() const;
    bool lost() const { return dead.load(); }
    bool testLose() { dead = true; return true; }           // checks only

    Held device;
    Queue sound, picture;
    std::string name;
    std::atomic<bool> dead { false };
    std::atomic<int> fails { 0 };          // counts everything the chip refused. Look at it before and after making things
    static std::atomic<int>& testRefuse() { static std::atomic<int> n { 0 }; return n; }     // checks only: refuse the n-th piece of memory from now, once
    static void complain (const std::string&);             // what lastError() says from now on

    static constexpr int kUavs = 10, kSrvs = 5, kNumbers = 8;

private:
    std::map<const void*, Kernel> kernels; std::mutex kernelLock;
    Gpu() = default;
    bool open();
    Buffer make (uint64_t bytes, bool shared);
};

struct Step
{
    enum What : uint8_t { Use, Bind, Numbers, Run, RunFrom, Wait, Copy } what = Wait;
    uint32_t slot = 0; std::array<uint32_t, 3> size {}; std::array<uint32_t, Gpu::kNumbers> numbers {};
    Buffer a, b; uint64_t at = 0, from = 0, bytes = 0; Kernel k;
};

// writes down the steps of a job. Where things go: settings 0, the loose numbers 1, t0-t4 from 4 on, u0-u9 from 10 on, as metal.sh has it
class Recorder
{
public:
    void use (const Kernel& k)                                   { Step s; s.what = Step::Use; s.k = k; steps.push_back (std::move (s)); }
    void settings (const Buffer& b, uint64_t offset = 0)         { bind (0, b, offset); }
    void number (int i, uint32_t v)                              { numbers[(size_t) i] = v; told = false; }
    void write (int slot, const Buffer& b, uint64_t offset = 0)  { bind (10 + slot, b, offset); }
    void read (int slot, const Buffer& b, uint64_t offset = 0)   { bind (4 + slot, b, offset); }
    void run (uint32_t x, uint32_t y = 1, uint32_t z = 1)        { tell(); Step s; s.what = Step::Run; s.size = { x, y, z }; steps.push_back (std::move (s)); }
    void runFrom (const Buffer& b, uint64_t offset)              { tell(); Step s; s.what = Step::RunFrom; s.a = b; s.at = offset; steps.push_back (std::move (s)); }   // three numbers in a buffer say how big
    void wait()                                  // everything before must be finished before anything after starts
    {
        if (steps.empty() || steps.back().what != Step::Wait) { Step s; s.what = Step::Wait; steps.push_back (std::move (s)); }
    }
    // on Windows these change what a buffer may be used for. Here only the waiting that comes with it is left
    void trade (const Buffer&, const Buffer&) { wait(); }
    void toRead (const Buffer&) { wait(); }
    void toWrite (const Buffer&) { wait(); }
    void toSizes (const Buffer&) { wait(); }
    void fromSizes (const Buffer&) { wait(); }
    void copy (const Buffer& to, uint64_t toAt, const Buffer& from, uint64_t fromAt, uint64_t bytes) { Step s; s.what = Step::Copy; s.a = to; s.at = toAt; s.b = from; s.from = fromAt; s.bytes = bytes; steps.push_back (std::move (s)); }
    void carry (const Buffer& to, uint64_t toAt, const Buffer& from, uint64_t fromAt, uint64_t bytes) { copy (to, toAt, from, fromAt, bytes); }

    std::vector<Step> steps;

private:
    void bind (int slot, const Buffer& b, uint64_t offset) { Step s; s.what = Step::Bind; s.slot = (uint32_t) slot; s.a = b; s.at = offset; steps.push_back (std::move (s)); }
    void tell() { if (! std::exchange (told, true)) { Step s; s.what = Step::Numbers; s.numbers = numbers; steps.push_back (std::move (s)); } }
    std::array<uint32_t, Gpu::kNumbers> numbers {}; bool told = false;
};

// one job's times, all in milliseconds
struct Times
{
    double send = 0;       // what it cost the calling thread to hand the job over
    double queue = 0;      // waiting on the chip before it started
    double run = 0;        // working on the chip
    double round = 0;      // from handing over to finished
};

class Line
{
public:
    // `slots` jobs that can be under way at once. `in` and `out` are the bytes each job carries to and from the chip.
    Line (std::shared_ptr<Gpu>, void* queue, int slots, uint64_t inBytes, uint64_t outBytes);
    ~Line();

    // write down what a job does, once per slot. The buffers handed over are that slot's own.
    void record (const std::function<void (Recorder&, int slot)>&);

    template <class T> T* in (int slot) const        { return reinterpret_cast<T*> (inBuf.as<uint8_t>() + inBytes * (uint64_t) slot); }
    template <class T> const T* out (int slot) const { return reinterpret_cast<const T*> (outBuf.as<uint8_t>() + outBytes * (uint64_t) slot); }
    uint64_t inAt (int slot) const  { return inBytes * (uint64_t) slot; }
    uint64_t outAt (int slot) const { return outBytes * (uint64_t) slot; }

    void send (int slot);                  // go
    bool done (int slot) const;            // finished?
    bool wait (int slot, double maxMs, bool spin = true);    // spin, then doze, until it is finished; false if it took longer, or went wrong
    void drain();                          // wait for everything under way
    bool lost() const { return gpu->lost(); }              // the chip gave up: every wait "succeeds" from then on, with old numbers
    bool good() const { return whole; }    // false: something could not be made, so don't record or send
    Times times (int slot) const;          // only once it is done

    int slots() const { return (int) jobs.size(); }
    Buffer inBuf, outBuf;

private:
    struct Job { std::vector<Step> steps; uint64_t ticket = 0; double sentAt = 0, sendMs = 0; };
    struct Said { std::atomic<uint64_t> ticket { 0 }, bad { 0 }; std::atomic<double> start { 0 }, end { 0 }; };      // what the chip said about the last job in a slot
    std::shared_ptr<Gpu> gpu;
    Held queue, event;
    std::vector<Job> jobs;
    std::shared_ptr<std::vector<Said>> said;            // outlives this line, if the chip answers late
    uint64_t inBytes, outBytes, last = 0;
    bool whole = true;
};
} // namespace tf
