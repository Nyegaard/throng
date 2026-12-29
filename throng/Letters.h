#pragma once
// What a mouth does for each consonant, and when. A consonant is never a sound of its own here, only a movement: the lips close, the tongue goes up, the folds
// open. The order and the times are those of throat/Say.cpp, where a listener's ears went over them.
#include "Throats.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <initializer_list>
#include <utility>

namespace tg
{
// What is sung on one note: up to six consonants, then the vowel (a spot on the chart; below 0: wherever the pad is), then up to three more when the note is let go
struct Syllable { char on[7] {}, off[4] {}; float x = -1, y = -1, lead = -1, quick = 1, roll = 3, every = 0.042f; bool same = false, once = false; };       // roll: how often the tongue strikes in an R, and s from one to the next. lead: s from the event to the vowel (below 0: as long as the consonants take). quick: below 1 they are over sooner. same: another note on the syllable before, whose last consonants have to wait. once: a letter that ends the last syllable and begins this one is said once

struct Doing
{
    int which[2] { -1, -1 }; float much[2] { 0, 0 };        // mouths out of Throats.h
    float velum = 0, apart = 0, voice = 1, calm = 1, puff = 1, top = 1e9f, base = 1e9f, floor = 0;        // the way to the nose; the folds: held open, swinging; how loud a hiss may be; the noise at the lips; the hiss begins no higher than base and no lower than floor, and ends no higher than top, Hz
    float pull = 0, pullX = 0.5f, pullY = 0.5f;               // on the way through another vowel: how far, and which
    void through (float x, float y, float a) { if (a > pull) { pull = a; pullX = x; pullY = y; } }
    bool both = false;        // two mouths at once, and each stays as shut as it is
    std::array<float, kLetters> pop {};           // and the hiss of each mouth by itself: louder in the moment a t or a k lets go, nothing while it closes
    Doing() { pop.fill (1); }
    void pops (char letter, float a) { if (const auto* p = std::strchr (kLetter, letter)) pop[(size_t) (p - kLetter)] = a; }
    void mouth (char letter, float a) { if (a <= 0.001f) return; const auto* p = std::strchr (kLetter, letter); if (! p) return; const int k = (int) (p - kLetter); for (int i = 0; i < 2; ++i) if (which[i] == k) { much[i] = std::max (much[i], a); return; } const int i = which[0] < 0 ? 0 : which[1] < 0 ? 1 : much[0] < much[1] ? 0 : 1; if (which[i] >= 0 && much[i] >= a) return; which[i] = k; much[i] = a; }
};

struct Key { float first, second; }; using Keys = std::initializer_list<Key>;
inline float along (float t, Keys k) { const auto* a = k.begin(); if (t <= a->first) return a->second; for (; a + 1 != k.end(); ++a) if (t < a[1].first) { float u = (t - a->first) / (a[1].first - a->first); u = u * u * (3 - 2 * u); return a->second + (a[1].second - a->second) * u; } return a->second; }

inline float kPop = 1, kRest = 0.5f, kEdge = 3, kEdgeHim = 2, kHerR = 1, kLight = 0, kCh = 1;          // how loud a k lets go, and the breath after it. how sharp a t is, hers and his: 0 as an s, 1 nearer to singers, 2 and 3 softer still. her r: 0 as short as his, 1 a little longer, and slower after a rest. the k before a t or p: 0 never lets go, above 0 a small one. how loud a ch is: 0 as it first was, with a start like a can being opened
inline float hold() { return kLight > 0 ? 0.11f : 0.08f; }        // s from that k to the t
// w, y (written j) and an English r (written q) are vowels that nobody stays on: oo, ee, and one in the middle. The same three end day, now and far
inline bool glides (char c) { return c == 'w' || c == 'j' || c == 'q'; }
inline void glide (char c, float a, Doing& to) { if (a > 0.001f) c == 'w' ? to.through (1, 0, a) : c == 'j' ? to.through (0.08f, 0.06f, a) : to.through (0.62f, 0.3f, 0.85f * a); }
inline bool hisses (char c) { return c && std::strchr ("sSfCxzv", c); }
inline bool silent (char c) { return c && std::strchr ("sSfCxhptk", c); }        // no voice in it
inline char mouthOf (char c) { switch (c) { case 'z': return 's'; case 'v': return 'f'; case 'n': case 'd': case 'r': case 'R': return 't'; case 'N': case 'g': return 'k'; case 'p': case 'b': return 'm'; default: return c; } }      // N: ng. r: one tap of the tongue, R: rolled
// from its first movement to the vowel, s. taps: s from the first to the last strike of an R
inline float leads (char c, char next = 0, float taps = 0.084f) { return glides (c) ? 0.13f : c == 't' && hisses (next) ? 0.225f : hisses (c) ? 0.19f : c == 'm' || c == 'n' || c == 'N' ? 0.19f : c == 'l' ? 0.155f : c == 'h' ? 0.14f : c == 'R' ? 0.086f + taps : c == 'r' ? 0.10f : c == 't' ? 0.18f : c == 'k' ? 0.165f : c == 'p' ? 0.155f : c && std::strchr ("bdg", c) ? 0.12f : 0.06f; }
// and how much earlier than the next consonant's vowel this one's would have been
inline float before (char c, char next) { return c == 't' && hisses (next) ? 0.f : glides (c) || glides (next) ? (hisses (c) ? 0.1f : 0.07f) : next == 'l' || next == 'r' || next == 'R' ? (hisses (c) ? 0.10f : 0.05f) : c == 'l' || c == 'r' ? 0.09f : c == 'k' && next && std::strchr ("tp", next) ? hold() : 0.115f; }
// when the breath of a new phrase begins, s before the vowel
inline float breathes (char c, char next = 0, float taps = 0.084f) { return glides (c) ? 0.12f : c == 't' && hisses (next) ? 0.17f : c == 'h' ? 0.13f : c == 'l' ? 0.13f : c == 'm' || c == 'n' || c == 'N' ? 0.16f : hisses (c) ? 0.17f : c == 'R' ? std::max (0.12f, 0.066f + taps) : c && std::strchr ("ptkbdg", c) ? 0.12f : c == 'r' ? 0.13f : 0.05f; }

// how loud a k lets go
inline float popped (bool cold, bool woman, float across) { return kPop * (cold ? 2.5f : 1.f) * (woman ? std::exp (along (across, { { 0.13f, 3.2f }, { 0.55f, 1.1f }, { 1, 1.8f } })) : 13); }

// t: s from the vowel. cold: after a rest, so the mouth is ready before the breath comes
inline void act (char c, char last, char next, float t, bool cold, bool woman, float across, float jaw, float roll, float every, Doing& to)      // across, jaw: where the vowel is on the chart, front to back and closed to open. last, next: the consonants around it, or 0
{
    const auto shut = [&] (float from, float closed, float opens, float open) { to.mouth (mouthOf (c), along (t, { { cold ? from - 0.08f : from, 0 }, { cold ? closed - 0.08f : closed, 1 }, { opens, 1 }, { open, 0 } })); };
    if (c && std::strchr ("nNdgrR", c) && t > -0.18f && t < 0) to.pops (mouthOf (c), 0);        // only what is meant to hiss does: without this the tap of his r had a click in it
    const bool after = last == 'k' || last == 'p'; const float edge = woman ? kEdge : kEdgeHim;
    switch (c)
    {
        case 'w': case 'j': case 'q': glide (c, along (t, { { cold ? -0.2f : -0.13f, 0 }, { cold ? -0.16f : -0.065f, 1 }, { -0.045f, 1 }, { 0.05f, 0 } }), to); break;
        case 'h': to.apart = std::max (to.apart, along (t, { { -0.14f, 0 }, { -0.075f, 0.35f }, { -0.04f, 0.35f }, { 0.025f, 0 } })); to.voice = std::min (to.voice, along (t, { { -0.13f, cold ? 0.f : 1.f }, { -0.08f, 0.3f }, { -0.02f, 0.3f }, { 0.035f, 1 } })); break;
        case 'l': { const float slow = woman ? 0 : 0.045f; const float from = woman ? -0.13f : -0.155f, less = cold ? 0.08f : 0; to.mouth ('l', (woman ? 1 : 1 - 0.1f * std::clamp ((jaw - 0.6f) / 0.4f, 0.f, 1.f)) * along (t, { { from - less, 0 }, { -0.065f - slow - less, 1 }, { -0.015f, 1 }, { 0.02f, 0 } })); break; }
        case 'm': case 'n': case 'N': shut (-0.14f, -0.085f, -0.015f, 0.015f); to.velum = std::max (to.velum, along (t, { { cold ? -0.26f : -0.12f, 0 }, { cold ? -0.2f : -0.08f, 1 }, { -0.03f, 1 }, { 0.0f, 0 } })); break;
        case 's': case 'S': case 'f': case 'C': case 'x': next && silent (next) ? shut (-0.19f, -0.12f, 0.f, 0.05f) : shut (-0.19f, -0.12f, -0.035f, 0.035f); to.apart = std::max (to.apart, along (t, { { -0.18f, 0 }, { -0.115f, 1 }, { -0.06f, 1 }, { -0.005f, 0 } })); to.voice = std::min (to.voice, along (t, { { -0.17f, cold ? 0.f : 1.f }, { -0.125f, 0 }, { -0.02f, 0 }, { 0.02f, 1 } })); break;
        case 'z': case 'v': shut (-0.15f, -0.095f, -0.03f, 0.03f); to.apart = std::max (to.apart, along (t, { { -0.14f, 0 }, { -0.09f, 0.18f }, { -0.05f, 0.18f }, { 0, 0 } })); to.voice = std::min (to.voice, along (t, { { -0.14f, 1 }, { -0.09f, 0.8f }, { -0.04f, 0.8f }, { 0.01f, 1 } })); break;
        // the mouth is shut for 60 to 80 ms, then lets go. The breath that follows is short after p, longer after k and longest after t, as in singers (68 ms until the voice is back after t, 23 after p)
        case 'p': { if (t > -0.17f && t < -0.058f) to.puff = 0; const bool soft = ! woman && ! cold; const float a = soft ? 0.3f : 0.5f; soft ? shut (-0.155f, -0.115f, -0.03f, 0.015f) : shut (-0.155f, -0.115f, -0.045f, -0.025f);       // his is slower and softer between vowels, or it is a k
            to.apart = std::max (to.apart, along (t, { { -0.12f, 0 }, { -0.07f, a }, { -0.05f, a }, { -0.006f, 0 } })); to.voice = std::min (to.voice, along (t, { { -0.14f, cold ? 0.f : 1.f }, { -0.11f, 0 }, { -0.022f, 0 }, { 0.014f, 1 } })); break; }
        case 't': // the tongue lets go to the narrow place of an s first, then to the vowel
            if (hisses (next))          // ts, ch: one movement. The tongue lies ready for the hiss behind the closed place and only the tip lets go
            {
                to.pops ('t', 0); const bool ch = next == 'S' && kCh > 0; const float later = ch ? 0.02f : 0; if (t > -0.13f) { if (ch) { to.pops (next, kCh * (woman ? 0.95f : 1.5f) * along (t, { { -0.118f, 0.15f }, { -0.093f, 1 }, { -0.065f, 0.8f }, { -0.045f, 0.3f } })); to.floor = woman ? 2600.f : 2200.f; to.top = woman ? 5000.f : 5500.f; } else to.pops (next, along (t, { { -0.122f, 1 }, { -0.114f, 2 }, { -0.104f, 2 }, { -0.092f, 1 } })); }
                to.mouth ('t', along (t, { { cold ? -0.305f : -0.225f + later, 0 }, { cold ? -0.265f : -0.185f + later, 1 }, { -0.118f, 1 }, { -0.104f, 0 } })); to.voice = std::min (to.voice, along (t, { { -0.21f + later, cold ? 0.f : 1.f }, { -0.18f + later, 0 }, { -0.02f, 0 }, { 0.02f, 1 } })); break;
            }
            if (t > -0.165f && t < 0) { to.top = along (edge, { { 0, 12000 }, { 1, woman ? 6500.f : 8000.f }, { 2, woman ? 6000.f : 6500.f }, { 3, 5500 } }); to.base = along (edge, { { 0, 5500 }, { 1, woman ? 3500.f : 4000.f }, { 2, 3000 }, { 3, 2600 } }); }          // real singers' t lies lower than an s, around 4.6 kHz. With all of hers it was 20 dB too sharp above 9 kHz
            if (t < 0) { const float tee = along (edge, { { 0, 4 }, { 1, woman ? 2.f : 3.f }, { 2, woman ? 1.4f : 2.f }, { 3, woman ? 0.9f : 1.3f } }), a = along (t, { { -0.075f, 0 }, { -0.066f, tee }, { -0.054f, tee }, { -0.044f, 0.5f }, { -0.02f, 0.5f }, { 0, 1 } }); to.pops ('t', a); if (t > -0.1f) to.pops ('s', a); }
            to.mouth ('t', along (t, { { cold ? -0.26f : after ? -0.165f : -0.18f, 0 }, { cold ? -0.22f : after ? -0.134f : -0.14f, 1 }, { -0.066f, 1 }, { -0.054f, 0 } })); to.mouth ('s', along (t, { { -0.10f, 0 }, { -0.08f, 1 }, { -0.045f, 1 }, { -0.018f, 0 } }));
            to.apart = std::max (to.apart, along (t, { { -0.135f, 0 }, { -0.08f, 1 }, { -0.045f, 0.8f }, { 0.002f, 0 } })); to.voice = std::min (to.voice, along (t, { { -0.165f, cold ? 0.f : 1.f }, { -0.135f, 0 }, { -0.02f, 0 }, { 0.02f, 1 } })); break;
        case 'k':
            if (next && std::strchr ("tp", next) && kLight > 0)          // a small k that the t cuts short
            {
                if (t > -0.17f && t < 0.08f) { const float pop = kLight * popped (cold, woman, across); to.pops ('k', along (t, { { -0.063f, 0 }, { -0.054f, pop }, { -0.043f, pop }, { -0.03f, 0 } })); to.puff = 0; }
                to.mouth ('k', along (t, { { cold ? -0.245f : -0.165f, 0 }, { cold ? -0.205f : -0.125f, 1 }, { -0.054f, 1 }, { -0.049f, 0.92f }, { -0.041f, 0.85f }, { -0.025f, 0 } }));
                to.apart = std::max (to.apart, along (t, { { -0.12f, 0 }, { -0.075f, 0.5f }, { -0.058f, 0.5f }, { -0.046f, 0.05f }, { -0.02f, 0 } })); to.voice = std::min (to.voice, along (t, { { -0.15f, cold ? 0.f : 1.f }, { -0.12f, 0 }, { hold() - 0.1f, 0 }, { hold() - 0.06f, 1 } })); break;
            }
            if (next && std::strchr ("tp", next))          // the k of sanctus: singers never let it go. It stays shut until the tip of the tongue is up as well, then opens behind it, and only the t is heard. With a pop of its own it was "ka-tchuk"
            {
                if (t > -0.17f && t < 0.06f) { to.pops ('k', 0); to.both = true; to.puff = 0; } const float then = hold() - 0.122f; to.mouth ('k', along (t, { { cold ? -0.245f : -0.165f, 0 }, { cold ? -0.205f : -0.125f, 1 }, { then, 1 }, { then + 0.03f, 0 } }));
                to.apart = std::max (to.apart, along (t, { { -0.12f, 0 }, { -0.07f, 0.7f }, { then, 0.7f }, { then + 0.05f, 0 } })); to.voice = std::min (to.voice, along (t, { { -0.15f, cold ? 0.f : 1.f }, { -0.12f, 0 }, { hold() - 0.1f, 0 }, { hold() - 0.06f, 1 } })); break;
            }
            if (t < 0) { const float pop = popped (cold, woman, across); to.pops ('k', along (t, { { -0.063f, 0 }, { -0.054f, pop }, { -0.043f, pop }, { -0.033f, kRest }, { -0.02f, kRest }, { 0, 1 } })); }      // one pop, as loud next to every vowel as singers' (her tongue meets the roof elsewhere for ee than for ah), then only breath: a hiss that goes on is a ch
            to.mouth ('k', along (t, { { cold ? -0.245f : -0.165f, 0 }, { cold ? -0.205f : -0.125f, 1 }, { -0.054f, 1 }, { -0.049f, 0.92f }, { -0.041f, 0.85f }, { -0.018f, 0 } })); to.apart = std::max (to.apart, along (t, { { -0.12f, 0 }, { -0.07f, 0.7f }, { -0.045f, 0.7f }, { -0.002f, 0 } })); to.voice = std::min (to.voice, along (t, { { -0.15f, cold ? 0.f : 1.f }, { -0.12f, 0 }, { -0.022f, 0 }, { 0.016f, 1 } })); break;
        case 'b': shut (-0.11f, -0.075f, -0.03f, -0.005f); break;
        case 'd': case 'g': shut (-0.102f, -0.067f, -0.03f, 0.005f); break;          // shorter than a b, and it lets go slowly: longer is a t, shorter an r
        case 'r': { const bool slow = woman && cold && kHerR > 0; const float up = woman && cold ? 0.006f : woman && kHerR > 0 ? 0.014f : 0.010f, ramp = slow ? 0.03f : 0.02f; to.mouth ('t', (slow ? 0.97f : 1) * along (t, { { -0.0375f - up / 2 - ramp, 0 }, { -0.0375f - up / 2, 1 }, { -0.0375f + up / 2, 1 }, { -0.0375f + up / 2 + ramp, 0 } })); break; }        // shorter than one would think: any longer and it is a d
        case 'R': { float a = 0; const int n = std::clamp ((int) roll, 1, 8); const float first = -0.0375f - (float) (n - 1) * every; for (float at = first; at < -0.03f; at += every) a = std::max (a, along (t, { { at - 0.024f, 0.2f }, { at - 0.004f, 1 }, { at + 0.004f, 1 }, { at + 0.024f, 0.2f } })); to.mouth ('t', a * along (t, { { first - 0.0485f, 0 }, { first - 0.0185f, 1 }, { -0.03f, 1 }, { 0.0f, 0.6f } })); break; }
        default: break;
    }
}
// where the mouth leaves the last vowel, and where it has this one, s from the vowel
inline std::pair<float, float> moves (char c) { return c == 'h' || (c && std::strchr ("ptk", c)) ? std::pair { -0.15f, -0.05f } : c == 'l' ? std::pair { -0.12f, 0.03f } : c == 'm' || c == 'n' || c == 'N' ? std::pair { -0.13f, -0.01f } : hisses (c) ? std::pair { -0.15f, 0.f } : c == 'r' || c == 'R' || (c && std::strchr ("bdg", c)) ? std::pair { -0.11f, -0.01f } : std::pair { -0.06f, 0.06f }; }

// the consonants after a vowel, when nothing follows. t: s since the note was let go. until: when the next of them begins
inline float until (char c) { return ! c ? 0.f : glides (c) ? 0.07f : hisses (c) ? 0.13f : std::strchr ("mnNl", c) ? 0.09f : 0.1f; }
inline void close (char c, float t, float until, Doing& to)
{
    if (glides (c)) { glide (c, along (t, { { -0.02f, 0 }, { 0.1f, 1 } }), to); return; }
    if (hisses (c)) { to.mouth (mouthOf (c), along (t, { { 0, 0 }, { 0.075f, 1 }, { until, 1 }, { until + 0.06f, 0 } })); to.apart = std::max (to.apart, along (t, { { 0.025f, 0 }, { 0.09f, 1 }, { 2, 1 } }));        // the mouth stays where it is until the breath is gone: opened before that, there is an h after the s
        to.voice = std::min (to.voice, along (t, { { 0.025f, 1 }, { 0.075f, 0 } })); return; }
    if (c == 'm' || c == 'n' || c == 'N') { to.mouth (mouthOf (c), along (t, { { 0, 0 }, { 0.06f, 1 }, { until + 0.02f, 1 }, { until + 0.06f, 0 } })); to.velum = std::max (to.velum, along (t, { { -0.03f, 0 }, { 0.05f, 1 }, { until, 1 }, { until + 0.04f, 0 } })); to.pops (mouthOf (c), 0); return; }
    if (c == 'l') { to.mouth ('l', along (t, { { 0, 0 }, { 0.07f, 1 }, { until, 1 }, { until + 0.05f, 0 } })); return; }
    if (c && std::strchr ("ptkbdg", c)) { to.mouth (mouthOf (c), along (t, { { 0, 0 }, { 0.045f, 1 }, { 0.115f, 1 }, { 0.14f, 0 } })); to.apart = std::max (to.apart, along (t, { { 0.03f, 0 }, { 0.08f, 1 }, { 0.17f, 1 }, { 0.3f, 0.5f } })); to.voice = std::min (to.voice, along (t, { { 0.01f, 1 }, { 0.05f, 0 } })); return; }
}
inline bool twins (char a, char b) { for (const char* p : { "td", "kg", "pb", "sz", "fv" }) if (std::strchr (p, a) && std::strchr (p, b)) return true; return a == b; }
// two syllables sung in one breath: what ends the first one belongs to the second. sanc-tus is sa-nktus to a mouth, and without this it was "satus"
inline Syllable joined (const Syllable& first, Syllable s)
{
    if (s.same) return s;
    char all[8] {}; int n = 0; for (const char c : first.off) if (c && n < 4) all[n++] = c; for (const char c : s.on) if (c) { if (s.once && n > 0 && twins (all[n - 1], c)) all[n - 1] = c; else if (n < 6) all[n++] = c; }
    for (int k = 0; k < n; ++k) if (all[k] == 'n' && (all[k + 1] == 'k' || all[k + 1] == 'g')) all[k] = 'N';
    std::memset (s.on, 0, sizeof (s.on)); std::copy_n (all, n, s.on); return s;
}
inline float lasts (char c) { return ! c ? 0.f : glides (c) ? 0.12f : hisses (c) ? (c == 's' ? 0.16f : 0.2f) : std::strchr ("mnNl", c) ? 0.17f : 0.17f; }      // how long the breath goes on for it
} // namespace tg
