#!/bin/zsh
# motion.sh KIND FIGHTER VICTIM [UNTIL]: runs/motion/<KIND>-<FIGHTER>.txt
export SDL_AUDIODRIVER=dummy; mkdir -p runs/motion; n=$1-$2
I="20:-"; for ((t=520;t<=1100;t+=40)); do I="$I,$t:1,$((t+4)):-"; done
rm -f runs/motion/$n.txt
MKD_MOTION=runs/motion/$n.txt MKD_CLOSE=1 MKD_WIN=0 MKD_FINISH=0,$1 timeout -k 2 90 ./scorpion --size 160x90 --fight "#$2" $3 --run ${4:-2200} --draw-from 9999 --input "$I" --shot runs/motion/$n.png > runs/motion/$n.log 2>&1
