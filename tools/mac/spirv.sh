#!/bin/sh
# spirv.sh <dxc> <out folder>: the card programs, as SPIR-V. The registers become numbers of buffers: b 0, t 4 and up, u 10 and up
set -e
mkdir -p "$2"; make() { "$1" -spirv -T cs_6_0 -E main -O3 -fspv-target-env=vulkan1.1 -fvk-b-shift 0 0 -fvk-t-shift 4 0 -fvk-u-shift 10 0 $4 -Fo "$2/$3.spv" "throng/$5.hlsl"; }
make "$1" "$2" mouth "" tg_mouth
for t in 1024 512 256; do make "$1" "$2" sing$t "-D THREADS=$t" tg_sing; make "$1" "$2" talk$t "-D THREADS=$t" tg_talk; done
ls -la "$2"
