#pragma once
// What is known about the consonants of the two people, and the mouths for them that Throng gets baked
#include "Matched.h"

namespace tf
{
inline void held (Shapes& s, bool lady)
{
    // tight: from the pressure the data set measured behind each printed mouth, with a known flow through it. jet: from the hiss it recorded there, 1 to 16 kHz (off by 3 dB, for the man's l by 5; its powers are per 46.9 Hz, as its own SPL shows)
    // f, sh (S) and ch (C as in ich, x as in ach): tight as above; jet, low and high from the colour of the two people's own recordings (within 4 to 6 dB from 0.4 to 14 kHz). How loud they are against the s is set by hand: sh the same, ch 1 to 4 dB less, f 7 less
    static const std::map<char, Shapes::Held> man { { 'f', { 0.28, { 0, 0.0009, 0, 0.02 }, 2500, 0, 16 } }, { 'S', { 0.79, { 0, 0, 0.02, 0 }, 0, 5500, 2.59 } }, { 'C', { 0.55, { 0, 0, 0, 0.02 }, 1000, 10000, 0.858 } }, { 'x', { 0.55, { 0.0181, 0, 0.02, 0.0132 }, 700, 0, 0.7 } }, { 'l', { 0.50, { 0.0099, 0, 0, 0 }, 4500, 9000, 1.13 } }, { 's', { 0.80, { 0.0476, 0, 0.0181, 0.0127 }, 4500, 9000, 1.13 } } };
    static const std::map<char, Shapes::Held> woman { { 'f', { 0.19, { 0, 0, 0.02, 0 }, 2500, 0, 20 } }, { 'S', { 0.47, { 0, 0.02, 0, 0 }, 5500, 2500, 47.8 } }, { 'C', { 0.50, { 0.02, 0, 0, 0 }, 5500, 2500, 25 } }, { 'x', { 0.12, { 0, 0.02, 0, 0 }, 0, 0, 0.931 } }, { 'l', { 0.58, { 0.0166, 0, 0, 0.0166 }, 5500, 10000, 6.5 } }, { 's', { 0.45, { 0.0270, 0, 0, 0.0029 }, 5500, 10000, 6.5 } } };
    s.held = lady ? woman : man;
}

// What the plugin's coarser grid needs instead (say_check.py: heard as often, and in every band as loud, as real singers' between two vowels; s and sh a few dB softer, as a listener's ears asked)
struct Hiss { double low, high, louder; };           // Hz: only what lies between; dB against the numbers above
inline Hiss tuned (char letter, bool lady)
{
    switch (letter)
    {
        case 's': return lady ? Hiss { 5500, 12000, 13 } : Hiss { 5500, 12000, 4 };            // 8 and 10 were as loud as real singers': a listener picked hers twice as loud and his half as loud, blind ("Sanctus", 28 Dec 2026)
        case 'S': return lady ? Hiss { 1500, 8000, 4 } : Hiss { 2700, 7000, 20 };
        case 'f': return lady ? Hiss { 1200, 8000, -13 } : Hiss { 1200, 8000, -11 };
        case 't': return { 2500, 9000, 20 };
        case 'k': return { 900, 3200, 30 };
        default: return { -1, -1, 0 };
    }
}

// The mouth for a consonant next to a vowel. l, s, S (sh), f, C (ich), x (ach) were scanned; m closes the lips; t presses the tip of the tongue against the roof of the mouth where s is narrowest, k the back of it further in
inline Pose saying (char letter, char vowel, bool lady, const Spot& tip, const Spot& back)
{
    Pose p; p.mix[vowel] = 1;
    switch (letter)
    {
        case 'm': p.shut = 1; break;
        case 't': p.tongue['s'] = 1; p.lump = { tip.x, tip.y, tip.z, 34, 7, 10, 1 }; break;
        case 'k': { const float front = std::strchr ("ieE", vowel) ? 12.f : std::strchr ("ya2", vowel) ? 6.f : 0.f; p.lump = { back.x, back.y + front, back.z - 15, 40, 11, 28, 1 }; } break;                          // back: the roof of the mouth, a little in front of where the nose begins. Never more than 6 mm from one vowel to the next: in between, the doors of both are mixed, and two walls in different places leak
        case 'l': p.tongue['l'] = 1; if (! lady) p.lump = { tip.x, tip.y, tip.z, 18, 8, 10, 1 }; break;                 // his is pressed further than in the scan, as in Say.cpp
        case 'S': p.mix.clear(); p.mix[vowel] = 0.35f; p.mix['S'] = 0.65f; p.tongue['S'] = 1; p.whole = 1; break;            // has lips of its own
        default: p.tongue[letter] = 1; p.whole = letter == 'C' || letter == 'x' ? 1.f : 0.f; break;
    }
    return p;
}
} // namespace tf
