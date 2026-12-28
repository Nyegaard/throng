// The picture's settings. Keep in step with ViewSettings in Plugin.cpp. Lengths are in cells of the throats
#include "../shared/layout.hlsli"
#define ROOM 2048
#define SIDE 32
#define MOST 45
struct Shown { float4 place, light, folds, lips; uint slot, map, nodes, cells, node; float wx, wy, pockets; };    // x (forward), y (away), z (up), size; how bright, how loud, seed, close by; where the folds and the lips are in the throat (w: how hard they work)
cbuffer View : register (b0) { float4 eye, ahead, right, upward; float lens, time, frame; uint count; float quick, close1, fade, pad; Shown shown[MOST]; };
