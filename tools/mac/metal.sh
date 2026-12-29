#!/bin/sh
# metal.sh <dxc> <spirv-cross> <out folder>: turns the kernels (throng/*.hlsl) into Metal, by way of SPIR-V. Registers become numbers of buffers: b from 0,
# t from 4 and u from 10 on, as shared/GpuMac.h has it. dxc has to be one that makes SPIR-V: the ones from its GitHub page do, the one in the Windows SDK doesn't. Runs on Linux as well.
# How many threads share a singer matters to a chip (an M4 Pro likes 1024 for vowels and 512 for words), and not every chip takes the most. So there
# are three of each in one file, the best first, and the plugin takes the first that fits
set -e
D="$1"; X="$2"; O="$3"; mkdir -p "$O"
one() { "$D" -spirv -T cs_6_0 -E main -O3 -fspv-target-env=vulkan1.1 -fvk-b-shift 0 0 -fvk-t-shift 4 0 -fvk-u-shift 10 0 $3 -Fo "$O/one.spv" "throng/$1.hlsl"; "$X" "$O/one.spv" --msl --msl-version 30000 --msl-decoration-binding --output "$O/one.metal"
    # short loops are written out one round after another on Windows; spirv-cross makes loops of them again
    sed -i.was -E 's/^( *)(for \((uint|int) (_[0-9]+) = 0u?; \4 < [2-8]u?;)/\1_Pragma("clang loop unroll(full)")\n\1\2/' "$O/one.metal"
    { echo "//threads $2"; cat "$O/one.metal"; echo; } >> "$O/$1.metal"; rm "$O"/one.*; }
rm -f "$O"/*.metal
one tg_mouth "64 1 1"
one tg_look "1024 1 1"
one tg_view "8 8 1"
for t in 1024 512 256; do one tg_sing "$t 1 1" "-D THREADS=$t"; done
for t in 512 1024 256; do one tg_talk "$t 1 1" "-D THREADS=$t"; done
grep -c "unroll(full)" "$O"/*.metal; ls -l "$O"
