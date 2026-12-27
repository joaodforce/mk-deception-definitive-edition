#!/bin/zsh
# check.sh BY KIND FIGHTER VICTIM [UNTIL]: the move by player BY; prints how it went; pictures runs/t/c<BY>-<KIND>-<FIGHTER>-*
export SDL_AUDIODRIVER=dummy; b=$1; n=c$b-$2-$3-$4
I="20:-"; for ((t=520;t<=${STOP:-1100};t+=40)); do I="$I,$t:$((b+1)),$((t+4)):-"; done
[ $b = 0 ] && f=("#$3" "$4") || f=("$4" "#$3")
find runs/t -name "$n-*.png" -delete
MKD_CLOSE=1 MKD_WIN=$b MKD_FINISH=$b,$2 timeout -k 2 50 ./scorpion --size 320x180 ${=ARENA:-} --fight $f[1] $f[2] --run ${5:-1900} --draw-from 1100 --every ${EV:-60} --input "$I" --shot runs/t/$n.png > runs/t/$n.log 2>&1; r=$?
echo "$n exit $r $(grep -a "finisher\|finish move" runs/t/$n.log | head -2 | tr '\n' ' ') $(grep -av "^arena\|finish" runs/t/$n.log | sort -u | head -2 | cut -c1-90| tr '\n' ' ')"
