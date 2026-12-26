#!/bin/zsh
# So many copies of the game on this computer race each other online in Motor Kombat, muted and without a window:
#   tools/race.sh [players] [ticks] [line]       line: ms one way, ms of jitter, percent lost, as 40,10,2
# Each drives by itself. What they tell is in tmp/race0.txt (the host's) and on, their last pictures next to it.
cd ${0:A:h}/..; mkdir -p tmp/nosaves; rm -f tmp/race*.(txt|png)(N)
export MKD_MEET=1 MKD_SAVES=$PWD/tmp/nosaves SDL_AUDIODRIVER=dummy MKD_ROUTER=${MKD_ROUTER:-none} MKD_CLIPBOARD=$PWD/tmp/clip MKD_LINE=${3:-0,0,0} MKD_ROOM=${1:-2} MKD_MOTOR_DRIVE=1 MKD_STAY=1
n=${1:-2}
for i in {0..$((n - 1))}; do
  if (( i == 0 )); then who=(MKD_HOST=3 MKD_NAME=HOST); else who=(MKD_JOIN=lan MKD_NAME=GUEST$i); fi
  env $who MKD_KART=$i nice ${EXE:-./scorpion} --screen 1 --run ${2:-3600} --size ${SIZE:-640x360} ${=MORE} --shot tmp/race$i.png > tmp/race$i.txt 2>&1 &
done
wait
for i in {0..$((n - 1))}; do echo "player $i"; grep "motor online\|meet\|over\|not\|bench" tmp/race$i.txt | tail -${LINES_MAX:-3}; done
