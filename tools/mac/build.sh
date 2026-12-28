#!/bin/sh
# build.sh <folder with the .spv from spirv.sh> <out folder>: turns them into Metal and builds one program with everything in it. On a Mac with Xcode, and spirv-cross from Homebrew
set -e
S="$1"; O="$2"; mkdir -p "$O"; CUT=""
for f in "$S"/*.spv; do n=$(basename "$f" .spv); spirv-cross "$f" --msl --msl-version 30000 --msl-decoration-binding --output "$O/$n.metal"; CUT="$CUT -Wl,-sectcreate,__DATA,__$n,$O/$n.metal"; done
clang++ -std=c++20 -O2 -fobjc-arc -arch arm64 -mmacosx-version-min=13.0 tools/mac/timing.mm -framework Foundation -framework Metal -framework IOKit $CUT -Wl,-sectcreate,__DATA,__tape,tools/mac/windows.tape -Wl,-sectcreate,__DATA,__throats,throng/throats.bin -o "$O/throng-timing"
ls -la "$O"
