#!/bin/sh
# build.sh <folder with the .metal from metal.sh> <out folder>: builds one program with everything in it. On a Mac with Xcode's command line tools
set -e
M="$1"; O="$2"; mkdir -p "$O"; CUT=""
for f in "$M"/*.metal; do n=$(basename "$f" .metal); CUT="$CUT -Wl,-sectcreate,__DATA,__$n,$f"; done
clang++ -std=c++20 -O2 -Wall -fobjc-arc -arch arm64 -mmacosx-version-min=13.0 tools/mac/timing.mm -framework Foundation -framework Metal -framework IOKit $CUT -Wl,-sectcreate,__DATA,__tape,tools/mac/windows.tape -Wl,-sectcreate,__DATA,__throats,throng/throats.bin -o "$O/throng-timing"
codesign -dv "$O/throng-timing" 2>&1 | grep -i signature
ls -la "$O"
