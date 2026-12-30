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
// six letters whose numbers were searched for: a recogniser had to hear them, and they had to be about as deep as real singers'. The r has its tongue where a sh has it, and round lips
struct Shape { float into, stays, leaves, out, x, y, pull, main, other, apart, voice, hiss; char at, with; };          // s until it is there, how long, when it goes (from the vowel), how long that takes; the vowel it leans to and how far; its own mouth and the one that helps, how much and then which; the folds; the hiss
// What is sung on one note: up to six consonants, then the vowel (a spot on the chart; below 0: wherever the pad is), then up to three more when the note is let go
struct Syllable { char on[7] {}, off[4] {}; float x = -1, y = -1, hx = -1, hy = -1, lead = -1, quick = 1, roll = 3, every = 0.042f; bool same = false, once = false, flows = false; float flow = 0;
#ifdef TG_TRIALS
    const Shape* trial = nullptr;          // other numbers for w, y, r, g, v and z, for a search
    const float* finish = nullptr;         // and for how a t, b, d or g ends a word
    const float* start = nullptr;          // and for an s or a t before a vowel
    const float* stop = nullptr; char stopOf = 0; bool stopEnds = false;          // and for a b, d, p or k: which one, and whether it is one that ends a word
    const float* starting (char c, char next) const { return ! stopEnds && stopOf && (c == stopOf || (next == stopOf && c && std::strchr ("wjq", c))) ? stop : nullptr; }
    const float* ending (char c) const { return stopEnds && c == stopOf ? stop : nullptr; }
#endif
};       // flows: its consonants overlap when one person sings it (flow: how much, the engine's own business). hx, hy: where the women sing that vowel, if it isn't the same spot: the chart is laid out by their mouths, not by Hz. roll: how often the tongue strikes in an R, and s from one to the next. lead: s from the event to the vowel (below 0: as long as the consonants take). quick: below 1 they are over sooner. same: another note on the syllable before, whose last consonants have to wait. once: a letter that ends the last syllable and begins this one is said once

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

inline float kPop = 1, kRest = 0.5f, kHerR = 1, kLight = 0, kCh = 1;          // how loud a k lets go, and the breath after it. her r: 0 as short as his, 1 a little longer, and slower after a rest. the k before a t or p: 0 never lets go, above 0 a small one. how loud a ch is: 0 as it first was, with a start like a can being opened
constexpr char kShaped[] = "wjqgvz";
inline Shape kShape[2][6] {
    { { .074f, .058f, -.014f, .086f, .984f, .599f, .947f, .816f, .613f, .097f, .868f, 1.312f, 'm', 'k' }, { .07f, .041f, -.014f, .062f, .054f, .11f, .647f, .362f, .158f, .096f, .854f, .176f, 'C', 'k' }, { .02f, .001f, -.021f, .024f, .744f, .524f, .443f, .023f, .959f, .096f, .737f, .392f, 'S', 'm' }, { .08f, .018f, -.018f, .065f, .413f, .395f, .151f, .964f, .045f, .153f, .834f, 2.084f, 'k', 'm' }, { .084f, .004f, -.067f, .022f, .9f, .822f, .277f, .593f, .806f, .457f, .87f, 3.995f, 'f', 'm' }, { .063f, .042f, -.006f, .058f, .214f, .479f, .186f, .636f, .396f, .192f, .86f, 3.003f, 's', 't' } },
    { { .075f, .069f, -.048f, .071f, .981f, .578f, .919f, .61f, .738f, .045f, .756f, .268f, 'm', 'k' }, { .053f, .018f, -.047f, .09f, .05f, .127f, .876f, .415f, .187f, .045f, .961f, .397f, 'C', 'k' }, { .027f, 0, -.033f, .024f, .883f, .636f, .603f, .969f, .352f, .055f, .644f, .708f, 'S', 'm' }, { .086f, .018f, .003f, .042f, .502f, .88f, .068f, .929f, .08f, .016f, .153f, 2.423f, 'k', 'm' }, { .067f, .032f, -.048f, .031f, .935f, .694f, .377f, .656f, .496f, .01f, .417f, 2.681f, 'f', 'm' }, { .068f, .042f, -.059f, .057f, .355f, .635f, .079f, 1, .045f, .072f, .941f, 2.056f, 's', 't' } } };
inline int shaped (char c) { const auto* p = c ? std::strchr (kShaped, c) : nullptr; return p ? (int) (p - kShaped) : -1; }
inline void form (const Shape& z, float t, bool cold, Doing& to)
{
    const float less = cold ? 0.07f : 0, a = along (t, { { z.leaves - z.stays - z.into - less, 0 }, { z.leaves - z.stays - less, 1 }, { z.leaves, 1 }, { z.leaves + z.out, 0 } });
    if (a > 0.001f && z.pull > 0) to.through (z.x, z.y, z.pull * a);
    to.mouth (z.at, z.main * a); if (z.other > 0.001f) { to.mouth (z.with, z.other * a); if (a > 0) to.both = true; }
    if (a > 0) to.pops (z.at, z.hiss);
    if (z.apart > 0) to.apart = std::max (to.apart, z.apart * a);
    to.voice = std::min (to.voice, 1 - (1 - z.voice) * a);
}
inline float hold() { return kLight > 0 ? 0.11f : 0.08f; }        // s from that k to the t
// w, y (written j) and an English r (written q) are vowels that nobody stays on: oo, ee, and one in the middle. The same three end day, now and far
inline bool glides (char c) { return c == 'w' || c == 'j' || c == 'q'; }
inline void glide (char c, float a, Doing& to) { if (a > 0.001f) c == 'w' ? to.through (1, 0, a) : c == 'j' ? to.through (0.08f, 0.06f, a) : to.through (0.62f, 0.3f, 0.85f * a); }
inline bool hisses (char c) { return c && std::strchr ("sSfCxzv", c); }
inline bool silent (char c) { return c && std::strchr ("sSfCxhptk", c); }        // no voice in it
inline char mouthOf (char c) { switch (c) { case 'z': return 's'; case 'v': return 'f'; case 'n': case 'd': case 'r': case 'R': return 't'; case 'N': case 'g': return 'k'; case 'p': case 'b': return 'm'; default: return c; } }      // N: ng. r: one tap of the tongue, R: rolled
// from its first movement to the vowel, s. taps: s from the first to the last strike of an R
inline float leads (char c, char next = 0, float taps = 0.084f) { return shaped (c) >= 0 ? 0.2f : c == 't' && hisses (next) ? 0.225f : hisses (c) ? 0.19f : c == 'm' || c == 'n' || c == 'N' ? 0.19f : c == 'l' ? 0.155f : c == 'h' ? 0.14f : c == 'R' ? 0.086f + taps : c == 'r' ? 0.10f : c == 't' ? 0.18f : c == 'k' ? 0.165f : c == 'p' ? 0.155f : c && std::strchr ("bdg", c) ? 0.12f : 0.06f; }
// In a word that flows, one person's consonants overlap: they take so much of their time, and a glide with more after it comes so much later, s. Two, three and four people do it less and less. When a whole choir does, it smears
inline float kTight = 0.85f, kSlide = 0.02f;
inline float flowing (int people) { return people <= 1 ? 1.f : people >= 4 ? 0.f : (4 - people) / 3.f; }
// But the lips have to be done with a w, and the tongue with a y, before a t, d or b lets go, or "so tender" is "so kender" and "my day" is "my tay". s from the one to the other: longer for a t, and before a d or b the glide itself is quicker. A p and a k aren't better for it
inline float parts (char c, char next) { return glides (c) && next && std::strchr ("tdb", next) ? (next == 't' ? 0.11f : 0.08f) : 0; }
inline float slides (char c, char next, float flow) { return glides (c) && next && parts (c, next) == 0 ? flow * kSlide : 0; }
// how much earlier than the next consonant's vowel this one's would have been
inline float before (char c, char next, float flow) { const float apart = parts (c, next); return apart > 0 ? apart : (1 - flow * (1 - kTight)) * (c == 't' && hisses (next) ? 0.f : glides (c) || glides (next) ? (hisses (c) ? 0.1f : 0.07f) : next == 'l' || next == 'r' || next == 'R' ? (hisses (c) ? 0.10f : 0.05f) : c == 'l' || c == 'r' ? 0.09f : c == 'k' && next && std::strchr ("tp", next) ? hold() : 0.115f); }
// a t alone at the end of a word: how long the breath goes on, and how fast it fades, s (also after a glide)
inline float kEndPlain = 0.12f, kEndFade = 0.03f;
// when the breath of a new phrase begins, s before the vowel
inline float breathes (char c, char next = 0, float taps = 0.084f) { return glides (c) ? 0.12f : c == 't' && hisses (next) ? 0.17f : c == 'h' ? 0.13f : c == 'l' ? 0.13f : c == 'm' || c == 'n' || c == 'N' ? 0.16f : hisses (c) ? 0.17f : c == 'R' ? std::max (0.12f, 0.066f + taps) : c && std::strchr ("ptkbdg", c) ? 0.12f : c == 'r' ? 0.13f : 0.05f; }

// how loud a k lets go
inline float popped (bool cold, bool woman, float across) { return kPop * (cold ? 2.5f : 1.f) * (woman ? std::exp (along (across, { { 0.13f, 3.2f }, { 0.55f, 1.1f }, { 1, 1.8f } })) : 13); }

// how a t after another consonant ends a word, his and hers: how long it is shut, s; the hiss as it lets go, and after that; how much longer, s; where that hiss ends and begins, kHz. And a b, d or g: how long it is shut; the voice behind it; how long it takes to open; its hiss; how far the folds go apart after it, and how long they take
inline float kTee[2][6] { { .055f, 1.825f, .474f, .014f, 7.324f, 2.625f }, { .076f, 2.836f, .804f, .006f, 7.837f, 4.783f } }, kDee[2][6] { { .039f, .94f, .055f, 1.26f, .651f, .037f }, { .035f, .423f, .037f, .454f, .612f, .025f } };
// A t after a glide (night, boat) in the same way, and last how long the breath goes on. Ten real singers let go of that one far more softly: 23 dB under the vowel (men) and 17 (women), and soon another 15 down. Only softer it was a d to a speech recogniser,
// so these were searched for: as quiet as theirs, and still a t
inline float kTie[2][7] { { .0807f, .4447f, .2716f, .0318f, 8.509f, 2.961f, .16f }, { .0974f, .5128f, .8279f, .0425f, 5, 4.933f, .16f } };
// a z and a v there: how closed, how far the folds are apart, the voice, the hiss, how long it stays and how long it takes to fade, s
inline float kZee[2][2][6] { { { 1, .408f, .958f, 4.078f, .058f, .052f }, { .499f, .537f, .726f, 4.654f, .025f, .053f } }, { { 1, .075f, .962f, 2.652f, .045f, .046f }, { .95f, .012f, .468f, 2.802f, .013f, .099f } } };

// an s before a vowel, his and hers, s from the vowel: the tongue leaves, and is gone; the breath is there, begins to fade, is gone; the voice comes back, and is there; how loud the hiss is
inline float kEss[2][8] { { -.035f, .035f, -.115f, -.06f, -.005f, -.02f, .02f, 1 }, { -.0088f, .0505f, -.1431f, -.0302f, .0101f, -.0384f, .0241f, 1 } };
// and a t: the tip lets go, and how long that takes; how loud, and the hiss after it; the narrow place behind it goes, and is gone; the folds, and when they have closed; the voice comes back, and is there; the hiss ends and begins, kHz
inline float kTea[2][12] { { -.0636f, .0189f, 2, .5f, -.0586f, -.0138f, .2945f, -.0115f, -.0439f, .0118f, 5.95f, 3.76f }, { -.0492f, .0276f, .9f, .5f, -.0351f, .0161f, .2142f, .0265f, -.0462f, .018f, 9.417f, 2.963f } };

// a b, d, p or k by numbers, before a vowel. 0 into it, 1 how long it is shut, 2 when it lets go, s from the vowel, 3 how long that takes; 4 the voice while it is shut, 5 when it comes back after that, 6 how long that takes; 7 the folds, 8 how long until they are closed again;
// 9 how loud it lets go (e to the), 10 for how long, 11 and the hiss after it (e to the); 12, 13 where that ends and begins, kHz; 14 how far it is still shut 7 ms later; 15, 16 the glide before it: how much later, how much slower; 17 the noise at the lips (e to the); 18 the hum behind the closed mouth of a b or d, through a nose that is open so far
inline void stopped (char c, const float* z, float t, bool cold, float loud, float rest, Doing& to)
{
    const char own = mouthOf (c); const bool voiced = c == 'b' || c == 'd', lips = own == 'm'; const float first = cold ? -9.f : 0.002f - leads (c), opens = z[2], open = opens + std::max (0.009f, z[3]), from = std::max (first, opens - z[1] - z[0]), shut = std::max (from + 0.012f, opens - z[1]), less = cold ? 0.08f : 0, then = std::max (shut + 0.003f, opens - 0.002f);
    if (z[18] > 0) to.velum = std::max (to.velum, z[18] * along (t, { { from - less, 0 }, { shut - less + 0.01f, 1 }, { std::max (shut - less + 0.012f, opens - 0.012f), 1 }, { std::max (shut - less + 0.014f, opens + 0.004f), 0 } }));
    to.mouth (own, along (t, { { from - less, 0 }, { shut - less, 1 }, { std::max (shut, opens), 1 }, { std::max (shut, opens) + 0.007f, z[14] }, { std::max (shut, opens) + open - opens, 0 } }));
    if (t < open + 0.03f && t > from - less) { const float pop = loud * std::exp (z[9]), after = rest * std::exp (z[11]); to.pops (own, along (t, { { opens - 0.009f, 0 }, { opens, pop }, { opens + z[10], pop }, { opens + z[10] + 0.01f, after } })); if (t > opens - 0.012f) { to.top = 1000 * z[12]; to.base = 1000 * z[13]; } if (lips) to.puff = t < opens - 0.009f ? 0.f : std::exp (z[17]); }
    to.apart = std::max (to.apart, along (t, { { shut, 0 }, { std::min (shut + 0.045f, then), z[7] }, { then + 0.002f, z[7] }, { then + 0.004f + z[8], 0 } }));
    to.voice = std::min (to.voice, along (t, { { shut - 0.02f, cold && ! voiced ? 0.f : 1.f }, { shut + 0.01f, z[4] }, { std::max (shut + 0.012f, opens + z[5]), z[4] }, { std::max (shut + 0.012f, opens + z[5]) + z[6], 1 } }));
}
// and one that ends a word. 0 into it, 1 how long it is shut, 2 how long it takes to let go; 3 the voice behind it, 4 and after it, 5 how fast that fades; 6 how loud it lets go, 7 the hiss after it (both e to the), 8 for how long; 9 the folds; 10, 11 where the hiss ends and begins, kHz; 12 how long the breath goes on; 13 the noise at the lips (e to the); 14 the hum behind a b or d
inline void endsShut (char c, const float* z, float t, Doing& to)
{
    const char own = mouthOf (c); const bool voiced = c == 'b' || c == 'd'; const float go = z[0] + z[1], open = go + std::max (0.012f, z[2]), a = std::exp (z[6]), b = std::exp (z[7]);
    if (z[14] > 0) to.velum = std::max (to.velum, z[14] * along (t, { { 0, 0 }, { z[0] + 0.01f, 1 }, { std::max (z[0] + 0.012f, go - 0.008f), 1 }, { std::max (z[0] + 0.014f, go + 0.004f), 0 } }));
    to.mouth (own, along (t, { { 0, 0 }, { z[0], 1 }, { go, 1 }, { open, 0 } })); to.pops (own, along (t, { { go - 0.009f, 0 }, { go, a }, { go + 0.01f, a }, { go + 0.02f, b }, { go + 0.021f + z[8], b }, { go + 0.045f + z[8], 0 } }));
    if (t > 0.03f) { to.top = 1000 * z[10]; to.base = 1000 * z[11]; if (own == 'm') to.puff = along (t, { { go - 0.009f, 0 }, { go, std::exp (z[13]) }, { go + 0.021f + z[8], std::exp (z[13]) }, { go + 0.045f + z[8], 0 } }); }
    if (voiced) { to.apart = std::max (to.apart, along (t, { { open, 0 }, { open + z[5], z[9] } })); to.voice = std::min (to.voice, along (t, { { 0.005f, 1 }, { z[0] + 0.005f, z[3] }, { go, z[3] }, { go + 0.01f, z[4] }, { open + 0.001f, z[4] }, { open + 0.002f + z[5], 0 } })); }
    else { to.apart = std::max (to.apart, along (t, { { 0.03f, 0 }, { 0.08f, z[9] }, { 2, z[9] } })); to.voice = std::min (to.voice, along (t, { { 0.01f, 1 }, { 0.05f, 0 } })); }
}

// Numbers for them that were searched for overnight, his (M) and hers (F): a recogniser had to hear them as often as it hears real singers', and they had to be no louder and no longer than theirs. G: after a glide (my day), V: after a vowel, N: after an n, m or l, R: after a rest, C: that, and before an l or r (dream). E: at the end of a word, X: there, after an n, m or l; H: only after an n or m, L: only after an l. Two at the end: VL a vowel and then an l (my blue), CL and CR a rest and then an l or an r
namespace shut
{
constexpr float DMG[19] { .0539f, .0352f, -.0497f, .0453f, .4352f, 0, .02f, .1953f, .0772f, -1.635f, .005f, -.1295f, 13.61f, 5.056f, .937f, .0095f, 1.075f, 0, .132f };
constexpr float DMN[19] { .0393f, .0472f, -.0492f, .0651f, .5361f, 0, .02f, .1366f, .0467f, -1.003f, .0177f, .9335f, 11.57f, 5.778f, .9189f, 0, 1, 0, .1532f };
constexpr float DMC[19] { .0336f, .0243f, -.0355f, .0676f, .7205f, 0, .02f, .1083f, .0202f, -2.531f, .0041f, -1.343f, 9.244f, 4.613f, .9444f, 0, 1, 0, .0898f };
constexpr float DFN[19] { .0428f, .0472f, -.041f, .0625f, .5896f, 0, .02f, .2827f, .0193f, 1.303f, .0168f, -1.267f, 11.68f, 2.074f, .8142f, 0, 1, 0, .0758f };
constexpr float DFR[19] { .0254f, .0122f, -.0424f, .0594f, .6225f, 0, .02f, .1269f, .0145f, 2.274f, .0079f, -2.945f, 8.396f, 7.663f, .9335f, 0, 1, 0, .0572f };
constexpr float DFC[19] { .0373f, .0589f, -.0558f, .0639f, .9754f, 0, .02f, .1739f, .0331f, 1.568f, .0191f, 1.354f, 12.66f, .795f, .9401f, 0, 1, 0, .0952f };
constexpr float BMG[19] { .0171f, .0726f, -.0492f, .0522f, .7582f, 0, .02f, .2156f, .0257f, -.8719f, .0087f, -.8647f, 13.51f, 7.047f, .8521f, -.0112f, 1.255f, .3829f, .0484f };
constexpr float BMV[19] { .0473f, .0667f, -.0481f, .0627f, .8203f, 0, .02f, .1661f, .0301f, -.4697f, .0056f, -1.786f, 14.64f, 3.829f, .9322f, 0, 1, .0166f, .0486f };
constexpr float BMR[19] { .0659f, .0167f, -.0437f, .0216f, .8406f, 0, .02f, .1484f, .0488f, -1.633f, .0133f, -.5554f, 11.34f, 6.773f, .9414f, 0, 1, .3721f, .0449f };
constexpr float BMC[19] { .0298f, .0223f, -.0231f, .0169f, .4012f, 0, .02f, .0046f, .0515f, .7726f, .0185f, .2127f, 6.264f, 1.855f, .6655f, 0, 1, -1.926f, .1676f };
constexpr float BFG[19] { .0218f, .0595f, -.0117f, .0279f, .724f, 0, .02f, .0661f, .0051f, .0505f, .0198f, -.6589f, 14.47f, 6.8f, .9168f, -.0152f, 1.128f, .1438f, 0 };
constexpr float BFV[19] { .0296f, .0267f, -.0456f, .0187f, .8067f, 0, .02f, .2923f, .008f, 1.341f, .0186f, -.3074f, 7.972f, 7.463f, .9458f, 0, 1, .8519f, .0018f };
constexpr float BFR[19] { .04f, .0139f, -.0442f, .0653f, .3789f, 0, .02f, .2647f, .039f, 1.916f, .0104f, .9919f, 7.065f, .802f, .928f, 0, 1, 1.135f, .0309f };
constexpr float BFC[19] { .0492f, .0312f, -.0731f, .0557f, .9633f, 0, .02f, .0474f, .0285f, 2.044f, .0157f, -1.884f, 14.57f, 6.867f, .9345f, 0, 1, 1.584f, .0894f };
constexpr float PMG[19] { .0318f, .0931f, -.07f, .0622f, .1104f, .0289f, .0477f, .5433f, .0681f, -1.73f, .0091f, -2.573f, 11.17f, 7.159f, .6623f, -.0081f, .8821f, -.9977f, 0 };
constexpr float PMC[19] { .0197f, .0375f, -.0499f, .053f, .0466f, .0115f, .0343f, .0106f, .0329f, -1.202f, .0186f, .85f, 15.06f, 2.614f, .8866f, 0, 1, .1731f, 0 };
constexpr float PFG[19] { .0583f, .0499f, -.0729f, .0291f, .0256f, .0333f, .0398f, .1405f, .071f, .596f, .0214f, .0879f, 14.97f, 5.435f, .9356f, .0366f, .9269f, -.0144f, 0 };
constexpr float KMG[19] { .0401f, .0645f, -.0291f, .0436f, .0383f, .0516f, .019f, .8732f, .0762f, -1.214f, .0113f, -2.622f, 15.33f, 7.677f, .8957f, .0164f, .6657f, 0, 0 };
constexpr float KMN[19] { .0652f, .048f, -.0047f, .0363f, .0448f, .0299f, .0353f, .9504f, .0528f, -1.279f, .0105f, .5318f, 13.71f, 1.12f, .3148f, 0, 1, 0, 0 };
constexpr float KFR[19] { .0302f, .0432f, -.0726f, .0669f, .0422f, .0304f, .0148f, .9771f, .0162f, -.8648f, .0046f, .7585f, 2.202f, 6.088f, .624f, 0, 1, 0, 0 };
constexpr float KFC[19] { .0216f, .0515f, -.0656f, .0588f, .1366f, .0683f, .0361f, .698f, .0765f, .7089f, .0051f, -1.105f, 11.13f, 2.987f, .7661f, 0, 1, 0, 0 };
constexpr float DME[16] { .0451f, .0384f, .0725f, .2286f, .3897f, .0485f, -.9721f, -1.057f, .0495f, .1565f, 10.33f, 5.849f, .1023f, 0, .0376f };
constexpr float DFE[16] { .0565f, .0421f, .0779f, .9151f, .4798f, .0956f, -2.423f, -1.091f, .0151f, .0473f, 11.66f, 3.841f, .1062f, 0, .0026f };
constexpr float BME[16] { .0484f, .0519f, .0644f, .7049f, .3652f, .0708f, 2.162f, .6008f, .0238f, .4788f, 13.32f, .8937f, .122f, -.1289f, .0001f };
constexpr float BMX[16] { .0478f, .0641f, .0456f, .261f, .6354f, .0826f, .4563f, .851f, .0557f, .759f, 14.52f, 7.459f, .1059f, .2341f, .0264f };
constexpr float KMX[16] { .0667f, .0702f, .0776f, 0, 0, 0, -1.413f, -2.956f, .0597f, .5583f, 2.45f, 1.408f, .147f, 0, 0 };
constexpr float KFX[16] { .0472f, .062f, .0785f, 0, 0, 0, 1.398f, 1.397f, .0276f, .8678f, 6.989f, 7.513f, .2318f, 0, 0 };
constexpr float BMVL[19] { .0401f, .0714f, -.0202f, .0527f, .3145f, 0, .02f, .0122f, .0709f, -.7094f, .0196f, -.1182f, 4.923f, 6.068f, .7729f, 0, 1.f, 1.543f, .0674f };
constexpr float BFCR[19] { .039f, .0195f, -.0356f, .0649f, .8117f, 0, .02f, .0229f, .0083f, .6332f, .0046f, .8476f, 11.59f, 7.88f, .9375f, 0, 1.f, 1.082f, .1105f };
constexpr float PMVL[19] { .0188f, .0932f, -.0106f, .0361f, .0378f, -.0019f, .0229f, .1603f, .0032f, -.3275f, .0228f, -2.757f, 3.058f, 7.728f, .3371f, 0, 1.f, .1154f, 0 };
constexpr float PMCL[19] { .0289f, .0448f, -.0309f, .0325f, .0756f, .0162f, .0133f, .0243f, .0054f, .2009f, .0194f, -1.881f, 6.675f, 1.374f, .8997f, 0, 1.f, -.1872f, 0 };
constexpr float KMCL[19] { .0171f, .0943f, -.0745f, .0475f, .3236f, -.0019f, .0482f, .5219f, .0608f, -.3085f, .0147f, -1.791f, 14.76f, 3.497f, .9433f, 0, 1.f, 0, 0 };
constexpr float DMH[16] { .0282f, .037f, .0772f, .4992f, .2208f, .0968f, -1.555f, -1.325f, .0551f, .2564f, 11.07f, 7.014f, .1139f, 0, .0401f, .0578f };
constexpr float DML[16] { .0307f, .0471f, .077f, .2575f, .3619f, .0485f, -.2505f, .937f, .0478f, .2701f, 14.69f, 1.62f, .2545f, 0, .0132f, .1343f };
constexpr float DFH[16] { .0336f, .0329f, .0778f, .8346f, .5165f, .1001f, .8753f, -.5026f, .016f, .6311f, 9.806f, 5.029f, .1019f, 0, .0044f, .0624f };
constexpr float DFL[16] { .0456f, .0565f, .0686f, .2118f, .6834f, .0393f, 1.064f, 1.223f, .0484f, .8777f, 14.88f, 7.59f, .1572f, 0, .021f, .0609f };
constexpr float PMH[16] { .0328f, .071f, .059f, 0, 0, 0, -2.711f, 1.036f, .0046f, .073f, 9.889f, 3.553f, .1351f, -.7132f, 0, .0606f };
constexpr float PML[16] { .049f, .0772f, .0746f, 0, 0, 0, .6809f, .1913f, .0398f, .3982f, 7.905f, 7.773f, .2755f, -.7679f, 0, .1172f };
constexpr float KMH[16] { .0614f, .0692f, .0684f, 0, 0, 0, -1.613f, -2.737f, .051f, .7328f, 4.396f, 5.186f, .2285f, 0, 0, .1142f };
}
// which of them, before a vowel. last, next: the consonants around it, or 0. Where there are none, what was there already was as good, or it hasn't been tried (before the tap of a Latin r). A Latin p and k were picked by ear and stay
inline const float* opening (char c, char last, char next, bool cold, bool woman, bool english)
{
    if (! c || ! std::strchr ("bdpk", c) || ((c == 'p' || c == 'k') && ! english) || (next && next != 'l' && next != 'q')) return nullptr;
    const bool more = next != 0, glide = glides (last), hum = last && std::strchr ("mnNl", last); if (last && ! glide && ! hum) return nullptr; using namespace shut;
    switch (c)
    {
        case 'd': return woman ? (more && (cold || hum) ? DFC : cold ? DFR : DFN) : cold ? DMC : glide ? DMG : DMN;
        case 'b': if (cold) return woman ? (next == 'q' ? BFCR : more ? BFC : BFR) : more ? BMC : BMR; if (more) return woman ? BFV : next == 'l' ? BMVL : BMV; return hum ? nullptr : woman ? BFG : glide ? BMG : BMV;
        case 'p': if (cold) return woman || ! more ? nullptr : next == 'l' ? PMCL : PMC; if (woman) return glide || more ? PFG : nullptr; return next == 'l' ? PMVL : glide && ! more ? PMG : nullptr;
        default: if (cold) return ! woman ? (next == 'l' ? KMCL : nullptr) : more ? KFC : KFR; if (hum) return ! more ? KMN : woman ? KFC : nullptr; return glide && ! woman ? KMG : nullptr;
    }
}
// and at the end of a word, when nothing follows
inline const float* ending (char c, char last, bool woman, bool english)
{
    const bool hum = last && std::strchr ("mnNl", last); if (last && ! hum && ! glides (last)) return nullptr; using namespace shut;
    const bool ell = last == 'l'; if ((c == 'p' || c == 'k') && ! english) return nullptr;
    switch (c)
    {
        case 'd': return hum ? (woman ? (ell ? DFL : DFH) : ell ? DML : DMH) : woman ? DFE : DME;
        case 'b': return woman ? nullptr : hum ? BMX : BME;
        case 'p': return woman || ! hum ? nullptr : ell ? PML : PMH;
        case 'k': return ! hum ? nullptr : woman ? KFX : ell ? KMX : KMH;
        default: return nullptr;
    }
}
// for one of the letters on a note: a glide before one of them gets out of its way
inline const float* opening (const Syllable& s, int j, bool cold, bool woman)
{
   #ifdef TG_TRIALS
    if (const float* z = s.starting (s.on[j], s.on[j + 1])) return z;
   #endif
    return glides (s.on[j]) && s.on[j + 1] ? opening (s.on[j + 1], s.on[j], s.on[j + 2], false, woman, s.flows) : opening (s.on[j], j > 0 ? s.on[j - 1] : 0, s.on[j + 1], cold, woman, s.flows);
}
inline const float* ending (const Syllable& s, int j, bool woman)
{
   #ifdef TG_TRIALS
    if (const float* z = s.ending (s.off[j])) return z;
   #endif
    return s.off[j + 1] ? nullptr : ending (s.off[j], j > 0 ? s.off[j - 1] : 0, woman, s.flows);
}

// t: s from the vowel. cold: after a rest, so the mouth is ready before the breath comes
inline void act (char c, char last, char next, float t, bool cold, bool woman, float across, float jaw, float roll, float every, Doing& to, const float* stop = nullptr, const Shape* trial = nullptr, const float* start = nullptr)      // stop: numbers for a b, d, p or k, or for the one after this glide. across, jaw: where the vowel is on the chart, front to back and closed to open. last, next: the consonants around it, or 0
{
    const auto shut = [&] (float from, float closed, float opens, float open) { to.mouth (mouthOf (c), along (t, { { cold ? from - 0.08f : from, 0 }, { cold ? closed - 0.08f : closed, 1 }, { opens, 1 }, { open, 0 } })); };
    if (c && std::strchr ("nNdrR", c) && t > -0.18f && t < 0) to.pops (mouthOf (c), 0);        // only what is meant to hiss does: without this the tap of his r had a click in it
    if (const int k = shaped (c); k >= 0) { form (trial != nullptr ? *trial : kShape[woman ? 1 : 0][k], t, cold, to); return; }
    const bool after = last == 'k' || last == 'p';
    if (stop != nullptr && ! glides (c)) { stopped (c, stop, t, cold, c == 'k' ? popped (cold, woman, across) : 1.f, c == 'k' ? kRest : 1.f, to); return; }
    if (stop != nullptr) { const bool quick = next == 'd' || next == 'b'; const float s = stop[15], w = stop[16]; glide (c, along (t, { { (quick ? -0.11f : -0.13f) * w + s, 0 }, { (quick ? -0.05f : -0.065f) * w + s, 1 }, { (quick ? -0.035f : -0.045f) * w + s, 1 }, { (quick ? 0 : 0.05f * w) + s, 0 } }), to); return; }
    switch (c)
    {
        case 'w': case 'j': case 'q': if (next == 'd' || next == 'b') { glide (c, along (t, { { -0.11f, 0 }, { -0.05f, 1 }, { -0.035f, 1 }, { 0, 0 } }), to); break; } glide (c, along (t, { { cold ? -0.2f : -0.13f, 0 }, { cold ? -0.16f : -0.065f, 1 }, { -0.045f, 1 }, { 0.05f, 0 } }), to); break;
        case 'h': to.apart = std::max (to.apart, along (t, { { -0.14f, 0 }, { -0.075f, 0.35f }, { -0.04f, 0.35f }, { 0.025f, 0 } })); to.voice = std::min (to.voice, along (t, { { -0.13f, cold ? 0.f : 1.f }, { -0.08f, 0.3f }, { -0.02f, 0.3f }, { 0.035f, 1 } })); break;
        case 'l': { const float slow = woman ? 0 : 0.045f; const float from = woman ? -0.13f : -0.155f, less = cold ? 0.08f : 0; to.mouth ('l', (woman ? 1 : 1 - 0.1f * std::clamp ((jaw - 0.6f) / 0.4f, 0.f, 1.f)) * along (t, { { from - less, 0 }, { -0.065f - slow - less, 1 }, { -0.015f, 1 }, { 0.02f, 0 } })); break; }
        case 'm': case 'n': case 'N': shut (-0.14f, -0.085f, -0.015f, 0.015f); to.velum = std::max (to.velum, along (t, { { cold ? -0.26f : -0.12f, 0 }, { cold ? -0.2f : -0.08f, 1 }, { -0.03f, 1 }, { 0.0f, 0 } })); break;
        case 's': if (! (next && silent (next)))
        {
            const float* z = start != nullptr ? start : kEss[woman ? 1 : 0]; shut (-0.19f, -0.12f, z[0], z[1]); if (z[7] != 1) to.pops ('s', z[7]);
            to.apart = std::max (to.apart, along (t, { { -0.18f, 0 }, { z[2], 1 }, { z[3], 1 }, { z[4], 0 } })); to.voice = std::min (to.voice, along (t, { { -0.17f, cold ? 0.f : 1.f }, { -0.125f, 0 }, { z[5], 0 }, { z[6], 1 } })); break;
        }
        [[fallthrough]];
        case 'S': case 'f': case 'C': case 'x': next && silent (next) ? shut (-0.19f, -0.12f, 0.f, 0.05f) : shut (-0.19f, -0.12f, -0.035f, 0.035f); to.apart = std::max (to.apart, along (t, { { -0.18f, 0 }, { -0.115f, 1 }, { -0.06f, 1 }, { -0.005f, 0 } })); to.voice = std::min (to.voice, along (t, { { -0.17f, cold ? 0.f : 1.f }, { -0.125f, 0 }, { -0.02f, 0 }, { 0.02f, 1 } })); break;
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
            {
                const float* z = start != nullptr ? start : kTea[woman ? 1 : 0];          // real singers' t lies lower than an s, around 4.6 kHz. With all of hers it was 20 dB too sharp above 9 kHz
                if (t > -0.165f && t < 0) { to.top = 1000 * z[10]; to.base = 1000 * z[11]; }
                if (t < 0) { const float a = along (t, { { z[0] - 0.009f, 0 }, { z[0], z[2] }, { z[0] + 0.012f, z[2] }, { z[0] + 0.022f, z[3] }, { -0.02f, z[3] }, { 0, 1 } }); to.pops ('t', a); if (t > z[0] - 0.034f) to.pops ('s', a); }
                to.mouth ('t', along (t, { { cold ? -0.26f : after ? -0.165f : -0.18f, 0 }, { cold ? -0.22f : after ? -0.134f : -0.14f, 1 }, { z[0], 1 }, { z[0] + z[1], 0 } })); to.mouth ('s', along (t, { { z[0] - 0.034f, 0 }, { z[0] - 0.014f, 1 }, { z[4], 1 }, { z[5], 0 } }));
                to.apart = std::max (to.apart, along (t, { { -0.135f, 0 }, { -0.08f, 1 }, { -0.045f, z[6] }, { z[7], 0 } })); to.voice = std::min (to.voice, along (t, { { -0.165f, cold ? 0.f : 1.f }, { -0.135f, 0 }, { z[8], 0 }, { z[9], 1 } })); break;
            }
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
inline void close (char c, float t, float until, char after, bool woman, Doing& to, const float* stop = nullptr, const float* trial = nullptr)
{
    if (stop != nullptr) { endsShut (c, stop, t, to); return; }
    if (glides (c)) { glide (c, along (t, { { -0.02f, 0 }, { 0.1f, 1 } }), to); return; }
    if (c == 'z' || c == 'v')          // is, heave: half a hum and half a hiss. Without the hum they are an s and an f
    {
        const float* z = trial != nullptr ? trial : kZee[woman ? 1 : 0][c == 'v' ? 1 : 0]; const float go = 0.07f + z[4], shut = along (t, { { 0, 0 }, { 0.07f, 1 }, { go, 1 }, { go + z[5] + 0.03f, 0 } }); to.mouth (mouthOf (c), z[0] * shut); if (c == 'v') if (const auto& s = kShape[woman ? 1 : 0][4]; s.other > 0) { to.mouth (s.with, s.other * shut); if (shut > 0) to.both = true; } to.pops (mouthOf (c), z[3]);
        to.apart = std::max (to.apart, along (t, { { 0.015f, 0 }, { 0.07f, z[1] }, { go, z[1] }, { go + z[5], 0.4f } })); to.voice = std::min (to.voice, along (t, { { 0.015f, 1 }, { 0.07f, z[2] }, { go, z[2] }, { go + z[5], 0 } })); return;
    }
    if (hisses (c)) { to.mouth (mouthOf (c), along (t, { { 0, 0 }, { 0.075f, 1 }, { until, 1 }, { until + 0.06f, 0 } })); to.apart = std::max (to.apart, along (t, { { 0.025f, 0 }, { 0.09f, 1 }, { 2, 1 } }));        // the mouth stays where it is until the breath is gone: opened before that, there is an h after the s
        to.voice = std::min (to.voice, along (t, { { 0.025f, 1 }, { 0.075f, 0 } })); return; }
    if (c == 'm' || c == 'n' || c == 'N') { to.mouth (mouthOf (c), along (t, { { 0, 0 }, { 0.06f, 1 }, { until + 0.02f, 1 }, { until + 0.06f, 0 } })); to.velum = std::max (to.velum, along (t, { { -0.03f, 0 }, { 0.05f, 1 }, { until, 1 }, { until + 0.04f, 0 } })); if (t < until + 0.03f) to.pops (mouthOf (c), 0); return; }          // the t of saint lets go again
    if (c == 'l') { to.mouth ('l', along (t, { { 0, 0 }, { 0.07f, 1 }, { until, 1 }, { until + 0.05f, 0 } })); return; }
    if (c == 't' && after)          // saint, rest: the tongue is up already and has less breath to let go of. It goes to the narrow place of an s first, as at the start of a word, or it is a p
    {
        const float* z = trial != nullptr ? trial : glides (after) ? kTie[woman ? 1 : 0] : kTee[woman ? 1 : 0]; const float go = 0.045f + z[0], a = along (t, { { go - 0.009f, 0 }, { go, z[1] }, { go + 0.012f, z[1] }, { go + 0.022f, z[2] }, { go + 0.022f + z[3], z[2] }, { go + 0.042f + z[3], 0 } });
        to.pops ('t', 0); if (t > 0.05f) { to.pops ('t', a); to.pops ('s', a); to.top = 1000 * z[4]; to.base = 1000 * z[5]; }
        to.mouth ('t', along (t, { { 0, 0 }, { 0.045f, 1 }, { go, 1 }, { go + 0.012f, 0 } })); to.mouth ('s', along (t, { { go - 0.034f, 0 }, { go - 0.014f, 1 }, { go + 0.085f, 1 }, { go + 0.145f, 0 } }));
        to.apart = std::max (to.apart, along (t, { { 0.03f, 0 }, { 0.08f, 1 }, { 2, 1 } })); to.voice = std::min (to.voice, along (t, { { 0.01f, 1 }, { 0.05f, 0 } })); return;
    }
    if (c && std::strchr ("bdg", c))          // the voice goes on behind a d and is heard for a moment after it, or it is a t
    {
        const float* z = trial != nullptr ? trial : kDee[woman ? 1 : 0]; const float go = 0.045f + z[0], open = go + z[2]; to.mouth (mouthOf (c), along (t, { { 0, 0 }, { 0.045f, 1 }, { go, 1 }, { open, 0 } })); if (t < open + 0.02f) to.pops (mouthOf (c), z[3]);
        to.apart = std::max (to.apart, along (t, { { open, 0 }, { open + z[5], z[4] } })); to.voice = std::min (to.voice, along (t, { { 0.01f, 1 }, { 0.05f, z[1] }, { go, z[1] }, { open, 1 }, { open + z[5], 0 } })); return;
    }
    if (c && std::strchr ("ptkbdg", c)) { to.mouth (mouthOf (c), along (t, { { 0, 0 }, { 0.045f, 1 }, { 0.115f, 1 }, { 0.14f, 0 } })); if (t < 0.06f) to.pops (mouthOf (c), 0);          // silent on the way up: without this, his t began with a tick as loud as the vowel
        to.apart = std::max (to.apart, along (t, { { 0.03f, 0 }, { 0.08f, 1 }, { 0.17f, 1 }, { 0.3f, 0.5f } })); to.voice = std::min (to.voice, along (t, { { 0.01f, 1 }, { 0.05f, 0 } })); return; }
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
inline float lasts (char c, char after, bool woman, const float* stop = nullptr) { return stop != nullptr ? stop[12] : ! c ? 0.f : glides (c) ? 0.12f : hisses (c) ? (c == 's' ? 0.16f : 0.2f) : std::strchr ("mnNl", c) ? 0.17f : c == 't' ? (glides (after) ? kTie[woman ? 1 : 0][6] : after ? 0.17f : kEndPlain) : 0.17f; }      // how long the breath goes on for it
} // namespace tg
