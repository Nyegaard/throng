#pragma once
// The baked mouths: for a man and a woman, 81 mouths on a vowel chart (every other one of every other row was scanned, the rest lie in between), on the grid the
// simulation uses. Made by throat/Bake.cpp from the Dresden Vocal Tract Dataset (Birkholz and others 2020, CC0).
//
//      front            back
//      i     y (ue)     u        close
//      e     2 (oe)     o
//      E(ae) a          O        open
#include <cstdint>
#include <cstring>
#include <vector>

namespace tg
{
constexpr int kAcross = 9, kDown = 9, kNodes = kAcross * kDown, kRoom = 2048, kSides = 10;      // kSides: six doors, how full, lips, skin, folds
constexpr int kLetters = 9; constexpr char kLetter[kLetters + 1] = "lsSfCxmtk";                          // consonants: S sh, C ch as in ich, x ch as in ach, m any with closed lips, t any with the tip of the tongue up, k any with its back up
constexpr double kCell = 5.617;                                                                  // mm. At 144,000 steps a second a head can be three quarters of the scanned size and no smaller

struct Person
{
    int cells = 0, nx = 0, ny = 0, nz = 0;
    std::vector<uint16_t> links;                      // [cell][6]: its neighbours (-x +x -y +y -z +z); `cells` for none
    std::vector<uint16_t> doors;                      // [2][node][cell][kSides] half floats: as they are, and with deeper pockets beside the larynx. Then [letter][3 x 3 nodes][cell][kSides]
    bool speaks = false; std::vector<float> facts, areas, nose; std::vector<uint32_t> gates;        // [letter][8]: mm2 per mm2 of its doors, mm2 beyond, two jets, Hz, Hz, loudness; [letter][9]: between the lips; [cell]: where the nose begins; [letter][cell]: doors across the narrowest place and two surfaces beyond it (tg_sing.hlsl)
    std::vector<uint16_t> map;                        // [z][y][x]: which cell is there; `cells` for none
    std::vector<float> mouth, air;                    // [node]: area between the lips and the volume, in cells
    std::vector<float> folds, lips;                   // [node][3]: where they are, in cells
};

// the file: "TGT2", number of people, then for each: cells nx ny nz, links, map, mouth, air, folds, lips, doors. "TGT1" is the same with half the doors: no deeper pockets. "TGT3" goes on with the consonants
inline bool read (const void* data, size_t size, std::vector<Person>& to)
{
    const auto* at = static_cast<const uint8_t*> (data); const auto* end = at + size; const auto get = [&] (void* p, size_t n) { if ((size_t) (end - at) < n) return false; std::memcpy (p, at, n); at += n; return true; };
    char magic[4]; int people = 0; if (! get (magic, 4) || (std::memcmp (magic, "TGT1", 4) != 0 && std::memcmp (magic, "TGT2", 4) != 0 && std::memcmp (magic, "TGT3", 4) != 0) || ! get (&people, 4) || people < 1 || people > 16) return false; to.clear();
    for (int k = 0; k < people; ++k)
    {
        Person p; if (! get (&p.cells, 4) || ! get (&p.nx, 4) || ! get (&p.ny, 4) || ! get (&p.nz, 4) || p.cells < 1 || p.cells >= kRoom || p.nx * p.ny * p.nz > 1 << 20) return false; const auto n = (size_t) p.cells;
        p.links.resize (n * 6); p.map.resize ((size_t) p.nx * p.ny * p.nz); p.mouth.resize (kNodes); p.air.resize (kNodes); p.folds.resize (kNodes * 3); p.lips.resize (kNodes * 3); const size_t half = kNodes * n * kSides, there = magic[3] >= '2' ? 2 * half : half; p.doors.resize (2 * half);
        if (! get (p.links.data(), n * 12) || ! get (p.map.data(), p.map.size() * 2) || ! get (p.mouth.data(), kNodes * 4) || ! get (p.air.data(), kNodes * 4) || ! get (p.folds.data(), kNodes * 12) || ! get (p.lips.data(), kNodes * 12) || ! get (p.doors.data(), there * 2)) return false;
        if (there == half) std::memcpy (p.doors.data() + half, p.doors.data(), half * 2);
        if (magic[3] == '3')
        {
            int letters = 0; if (! get (&letters, 4) || letters != kLetters) return false; p.facts.resize (kLetters * 8); p.areas.resize (kLetters * 9); p.nose.resize (n); p.gates.resize (kLetters * n); const size_t vowels = p.doors.size(), more = kLetters * 9 * n * kSides; p.doors.resize (vowels + more);
            if (! get (p.facts.data(), p.facts.size() * 4) || ! get (p.areas.data(), p.areas.size() * 4) || ! get (p.nose.data(), n * 4) || ! get (p.gates.data(), p.gates.size() * 4) || ! get (p.doors.data() + vowels, more * 2)) return false; p.speaks = true;
        }
        to.push_back (std::move (p));
    }
    return true;
}
} // namespace tg
