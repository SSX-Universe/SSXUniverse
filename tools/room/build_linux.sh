#!/bin/sh
# Builds the room program for Linux, needing only g++ 13 or later: sh tools/room/build_linux.sh [output file]
# It has everything in it (-static), so it runs on any x64 Linux.
set -e
cd "$(dirname "$0")/../.."
out="${1:-build/room-linux/ssx-room}"
mkdir -p "$(dirname "$out")"
objects="$(mktemp -d)"
trap 'rm -rf "$objects"' EXIT
flags="-std=c++20 -O2 -fsigned-char -Wall -Wextra -Wno-missing-field-initializers -Wno-ignored-qualifiers -Iengine/core/include -Iengine/platform/include -Iengine/net/include -Ionline/include
  -Igames/ssx/include -Igames/tricky/include -Igames/ssx3/include"
number=0
pids=""
for source in engine/core/src/log.cpp engine/core/src/same_math.cpp engine/platform/src/udp.cpp engine/net/src/*.cpp \
    online/src/course_motion.cpp online/src/ground.cpp online/src/options.cpp online/src/chat.cpp online/src/party.cpp online/src/rider_state.cpp online/src/rider_wire.cpp \
    games/ssx/src/events.cpp games/tricky/src/events.cpp games/ssx3/src/events.cpp room/src/*.cpp; do
  number=$((number + 1))
  g++ $flags -c "$source" -o "$objects/$number.o" &
  pids="$pids $!"
done
for pid in $pids; do wait "$pid"; done
g++ -static -s "$objects"/*.o -o "$out"
"$out" --version
