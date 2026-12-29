#!/bin/zsh
# The network code under attack, with memory checks: run.sh [seconds] [seed]
cd ${0:A:h}; O=../../tmp/attack; mkdir -p $O
F=(-g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all $(pkg-config --cflags sdl3) -I../../src -I../../third_party); L=($(pkg-config --libs sdl3))
clang $F -c ../../third_party/monocypher/monocypher.c -o $O/mono.o && clang $F -c ../../src/stun.c -o $O/stun.o && clang $F -c -DSIDE=host_ -DIS_HOST=1 side.c -o $O/host.o && clang $F -c -DSIDE=guest_ -DIS_HOST=0 side.c -o $O/guest.o && clang $F attack.c $O/{host,guest,mono,stun}.o -o $O/attack $L && clang $F player.c $O/mono.o -o $O/player $L || exit 1
clang $F -c -DSIDE=host_ -DIS_HOST=9 side.c -o $O/host9.o || exit 1
for i in {0..8}; do clang $F -c -DSIDE=g${i}_ -DIS_HOST=$i side.c -o $O/g$i.o & done; wait
clang $F many.c $O/{host9,g{0..8},mono,stun}.o -o $O/many $L || exit 1
for i in {0..7}; do clang $F -w -c -DME=$i room_side.c -o $O/room$i.o & done; wait
clang $F -w room.c $O/room{0..7}.o -o $O/room $L || exit 1
export MKD_STUN=127.0.0.1:26005,127.0.0.1:26004
MKD_FAST=20 $O/attack ${1:-20} ${2:-1} & MKD_FAST=20 $O/many ${1:-20} ${2:-1} & $O/player ${1:-20} ${2:-1} & $O/room ${1:-20} ${2:-1} & wait
