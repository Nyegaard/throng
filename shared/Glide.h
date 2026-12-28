#pragma once
// A knob that glides twice over, once per chunk, so that neither the change nor its beginning can be heard as a click.
#include <cmath>

namespace tf
{
struct Glide
{
    float mid = 0, now = 0; bool set = false;
    // share: how much of the way it goes in one step, see shareOf. The first value after forget() is taken as it is
    float to (float want, float share)
    {
        if (! set) { mid = now = want; set = true; }
        mid += (want - mid) * share; now += (mid - now) * share; if (std::abs (now - want) + std::abs (mid - want) < 1e-5f * (1 + std::abs (want))) mid = now = want; return now;
    }
    void forget() { set = false; }                 // when nothing sounds nobody can hear a jump
    static float shareOf (float chunkSeconds, float seconds) { return 1 - std::exp (-chunkSeconds / seconds); }
};
}
