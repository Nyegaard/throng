#!/bin/sh
# metal.sh <dxc> <spirv-cross> <out folder>: turns the card programs into Metal, by way of SPIR-V. The registers become numbers of buffers: b 0, t 4 and up, u 10 and up. Runs on Linux as well
set -e
D="$1"; X="$2"; O="$3"; mkdir -p "$O"
make() { "$D" -spirv -T cs_6_0 -E main -O3 -fspv-target-env=vulkan1.1 -fvk-b-shift 0 0 -fvk-t-shift 4 0 -fvk-u-shift 10 0 $2 -Fo "$O/$1.spv" "throng/$3.hlsl"; "$X" "$O/$1.spv" --msl --msl-version 30000 --msl-decoration-binding --output "$O/$1.metal"
    # the pages of a singer are written out one after another on Windows; spirv-cross makes loops of them again
    sed -i -E 's/^( *)(for \(uint (_[0-9]+) = 0u; \3 < [248]u;)/\1_Pragma("clang loop unroll(full)")\n\1\2/' "$O/$1.metal"; }
make mouth "" tg_mouth
for t in 1024 512 256; do make sing$t "-D THREADS=$t" tg_sing; make talk$t "-D THREADS=$t" tg_talk; done
grep -c "unroll(full)" "$O"/*.metal
