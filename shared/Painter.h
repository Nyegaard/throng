#pragma once
// Pictures drawn by the card from the very memory the sound lives in, then handed to JUCE as an ordinary image.
//
// A frame is cut into short jobs sent one after another on the drawing queue. That matters: one long picture job
// (10 ms) held sound up for just as long when measured, sixteen short ones hardly at all.
#include <juce_gui_basics/juce_gui_basics.h>
#include "Gpu.h"

namespace tf
{
// What a plugin draws. All of it runs on the painter's own thread
struct Artist
{
    virtual ~Artist() = default;
    virtual int jobs() const = 0;                                         // how many jobs come before the picture itself
    virtual uint64_t settingsBytes() const = 0;
    virtual bool begin (void* settings, int w, int h, double dt) = 0;     // fill in this frame's numbers; false: nothing to draw yet
    virtual bool changed() = 0;                                           // true once if the jobs must be written down again
    virtual bool wants (int job) { juce::ignoreUnused (job); return true; }
    virtual void job (Recorder&, int job, Line&, int slot) = 0;
    virtual bool calm() const { return false; }                           // nothing in the picture moves: once in a while will do
    virtual void forget() = 0;                                            // the card is gone: let go of everything that was on it
    virtual void band (Recorder&, const Buffer& canvas, uint32_t w, uint32_t y, uint32_t rows) = 0;   // draw these rows
};

class Painter : private juce::Thread, private juce::AsyncUpdater
{
public:
    Painter (std::shared_ptr<Gpu> g, Artist& a) : Thread ("Throng pictures"), gpu (std::move (g)), artist (a) { startThread (juce::Thread::Priority::normal); }
    ~Painter() override { stop(); }
    void stop() { stopThread (4000); cancelPendingUpdate(); }

    void setSize (int w, int h) { wantW = juce::jlimit (16, 2200, w) & ~7; wantH = juce::jlimit (16, 1400, h) & ~7; }
    juce::Point<int> size() const { return { haveW, haveH }; }      // from inside job() and band()
    juce::Image latest() const { const juce::ScopedLock l (lock); return shown; }
    std::function<void()> onFrame;
    std::atomic<bool> watched { true };       // false: the window is hidden, so don't draw
    std::atomic<float> soundLoad { 0 };       // how much of the card's time the sound needs, 0 to 1. Above a half pictures come half as often
    std::atomic<float> frameMs { 0 };         // how long the card worked on one picture

private:
    static constexpr int kBands = 12;
    void handleAsyncUpdate() override { if (onFrame) onFrame(); }

    void run() override
    {
        double last = nowMs();
        while (! threadShouldExit())
        {
            const double t0 = nowMs();
            if (gpu->lost()) { line.reset(); canvas = {}; artist.forget(); gpu.reset(); return; }      // nobody gets a new one while we hold on to this
            if (! watched) { wait (50); last = nowMs(); continue; }
            const int w = wantW, h = wantH;
            if (w > 0 && h > 0 && ! isUpdatePending())
            {
                const bool fresh = artist.changed();
                if (line == nullptr || w != haveW || h != haveH || fresh) write (w, h);
                if (artist.begin (settings.data(), w, h, juce::jmin (0.1, (t0 - last) * 0.001)) && line != nullptr) draw();
                last = t0;
            }
            const double every = artist.calm() ? 120.0 : soundLoad > 0.5f ? 33.0 : 16.0;
            wait (juce::jmax (1, (int) (every - (nowMs() - t0))));
        }
        line.reset();
    }

    void write (int w, int h)
    {
        haveW = w; haveH = h; jobs = artist.jobs(); rows = (h + kBands - 1) / kBands;
        line.reset();
        const auto bytes = (artist.settingsBytes() + 255) & ~255ull;
        settings.assign ((size_t) bytes, 0);
        line = std::make_unique<Line> (gpu, gpu->picture.Get(), jobs + kBands, bytes, (uint64_t) w * (uint64_t) rows * 4);
        canvas = gpu->onCard ((uint64_t) w * (uint64_t) h * 4);
        if (! line->good() || ! canvas) { line.reset(); wait (1000); return; }          // no room on the card for a picture: the sound comes first
        line->record ([&] (Recorder& r, int s)
        {
            r.settings (line->inBuf, line->inAt (s));
            if (s < jobs) { artist.job (r, s, *line, s); return; }
            const int y = (s - jobs) * rows, n = juce::jmin (rows, h - y);
            if (n <= 0) return;
            artist.band (r, canvas, (uint32_t) w, (uint32_t) y, (uint32_t) n);
            r.wait();
            r.copy (line->outBuf, line->outAt (s), canvas, (uint64_t) w * (uint64_t) y * 4, (uint64_t) w * (uint64_t) n * 4);
        });
    }

    void draw()
    {
        double busy = 0;
        for (int s = 0; s < line->slots() && ! threadShouldExit(); ++s)
        {
            if (s < jobs && ! artist.wants (s)) continue;
            std::memcpy (line->in<char> (s), settings.data(), settings.size());
            line->send (s);
            if (! line->wait (s, 1000, false)) return;
            busy += line->times (s).run;
        }
        frameMs = (float) busy;
        juce::Image img (juce::Image::ARGB, haveW, haveH, false, juce::SoftwareImageType());
        {
            juce::Image::BitmapData d (img, juce::Image::BitmapData::writeOnly);
            for (int s = 0; s < kBands; ++s)
                for (int y = 0; y < rows && s * rows + y < haveH; ++y)
                    std::memcpy (d.getLinePointer (s * rows + y), line->out<uint32_t> (jobs + s) + y * haveW, (size_t) haveW * 4);
        }
        { const juce::ScopedLock l (lock); shown = img; }
        triggerAsyncUpdate();
    }

    std::shared_ptr<Gpu> gpu;
    Artist& artist;
    std::unique_ptr<Line> line;
    Buffer canvas;
    std::vector<char> settings;
    std::atomic<int> wantW { 0 }, wantH { 0 };
    int haveW = 0, haveH = 0, jobs = 0, rows = 0;
    juce::Image shown;
    juce::CriticalSection lock;
};
} // namespace tf
