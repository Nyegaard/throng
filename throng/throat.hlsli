// What the kernels of Throng have in common
#include "../shared/layout.hlsli"
#define ROOM 2048           // cells a singer can have: whole pages of THREADS
#ifndef THREADS
#define THREADS 1024        // that look after one singer together (tools/mac tries fewer)
#endif
#define PAGES (ROOM / THREADS)
#define kNone 0xffffffffu
#define HELD 128            // numbers kept for a singer from chunk to chunk
#define SIDES 5             // a cell of a mouth is five words: two half floats each (the six doors, how full, lips, skin, folds)

struct Singer               // Engine.h has the same
{
    uint slot, cells, links, nodes;                 // whose state; where this person's tables begin
    uint seed, fresh, newest, node;                 // newest: which of the three mouths is the latest; node: the lower left one of the four it is mixed from
    float wx, wy, lam0, lam1;                       // how much of each; how far sound gets in one step, in cells, at the beginning and the end of the chunk
    float carry0, carry1, hz0, hz1;                 // the plug of air between the lips; cycles per step
    float push0, push1, much0, much1;               // Pa in the lungs; how far the folds swing
    float open0, open1, behind, lag;                // m between the folds at rest, all along and at the back; radians between their lower and upper edges
    float length, swing, thick, rough;              // m; noise
    float start, zip, skew, jitter;                 // where in the chunk they begin, 0 to 1; radians the back end of the folds is behind the front end; how much slower they open than close; how unlike one swing is to the next in time
    float shimmer, give, slow, rub, soak; uint dice; float pockets, spare;     // and in width; the walls and the losses against the usual ones; whose dice; how much of the deep pockets
    // for those who sing words (tg_talk.hlsl)
    uint says0, says1, said, gates;                 // which consonants the mouth is doing (kNone: none); where their mouths begin; where the doors across the narrowest place are listed
    uint nose, gated, opener, sunk;               // where it is told which cells the nose begins at; is there a narrow place to look after (2: it goes, 3: it comes, over this chunk); the first chunk with words; where in `state` it is kept how far the skin has moved
    float mouth0, mouth1, velum0, velum1;           // how much of the two at the end of the chunk (mouth1 below 0: and both are shut at once, tg_mouth.hlsl); cm2 between mouth and nose
    float sigh0, sigh1, hiss0, hiss1;               // folds that stand open, 0 to 1; how loud the jet is
    float tight, beyond, jet1, jet2;                // the narrowest place against its doors; mm2 behind it; where along the jet its noise comes from
    float low, high, puff, dark;                    // Hz: only the noise between these two is left; noise at the lips; how high the noise between open folds reaches
};
