#!/bin/zsh
# back.sh BY KIND FIGHTER VICTIM: the game with and without going back must agree in every tick; LOOKS=n for an outfit
export SDL_AUDIODRIVER=dummy; b=$1; I="20:-"; for ((t=520;t<=${STOP:-1000};t+=40)); do I="$I,$t:$((b+1)),$((t+4)):-"; done
[ $b = 0 ] && f=("#$3" "$4") || f=("$4" "#$3"); o=$(mktemp -d)
for k in 0 7,1000; do MKD_AGREE=1 MKD_BACK=$k MKD_CLOSE=1 MKD_WIN=$b MKD_FINISH=$b,$2 timeout 100 ./scorpion --fight $f[1] $f[2] ${LOOKS:+--looks} $LOOKS --run ${5:-1850} --input "$I" --shot $o/p.png > $o/$k 2>&1 & done; wait
a=$(grep -ac "^A " $o/0); c=$(grep -ac "^A " $o/7,1000); d=$(diff <(grep -a "^A " $o/0) <(grep -a "^A " $o/7,1000) | grep "^>" | head -1)
echo "$3 $4 $2: $a $c ticks, $(grep -ac 'finish move' $o/0) moves, ${d:-same}$(grep -a "cannot go" $o/7,1000 | head -1)"; rm -r $o
