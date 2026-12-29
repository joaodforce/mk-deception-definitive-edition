#!/bin/zsh
# Is an online match the same however many pictures a computer draws, and however often it goes back? It plays a match that src/diary.c wrote down
# (ours, or a player's) three times on each stage: without pictures, with one for every tick, and going back up to 7 ticks all the time. Muted:
#   tools/drawn.sh match.txt [stage number...]        (without a number: the one they had picked)
# This goes the whole way through the pages as online play does. tools/same.sh starts right in the fight, where the snow of the Frozen Katakombs is missing.
cd ${0:A:h}/..; export SDL_AUDIODRIVER=dummy MKD_ROUTER=none MKD_TAILNET=none MKD_SAVES=$(mktemp -d) MKD_REPLAY=${1:A}; shift
work=$(mktemp -d); stages=($*); [[ $#stages = 0 ]] && stages=(picked)
one() {
  local n=$1 o=$work/$1; [[ $n != picked ]] && export MKD_STAGE=$n || unset MKD_STAGE
  local how=(--screen 1 --run 999999 --size 320x180 --shot $o.png)
  nice ${MKD_GAME:-./scorpion} $how 2>&1 | grep -a "^R " > $o.a
  nice ${MKD_GAME:-./scorpion} $how --draw-from 1 2>&1 | grep -a "^R " > $o.b
  MKD_REPLAY_BACK=7 nice ${MKD_GAME:-./scorpion} $how 2>&1 | grep -a "^R " > $o.c
  local said="$(wc -l < $o.a) ticks"
  [[ -s $o.a ]] || said="NOTHING PLAYED"
  cmp -s $o.a $o.b || said+=", DIFFERENT when drawn: $(diff $o.a $o.b | sed -n 2p)"
  cmp -s $o.a $o.c || said+=", DIFFERENT when going back: $(diff $o.a $o.c | sed -n 2p)"
  echo "stage $n: $said"; rm -f $o.*
}
for ((i = 1; i <= $#stages; i += 2)); do one $stages[i] & [[ -n $stages[i+1] ]] && one $stages[i+1] & wait; done
rm -rf $work $MKD_SAVES
