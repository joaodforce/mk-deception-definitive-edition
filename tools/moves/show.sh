#!/bin/zsh
# show.sh FIGHTER VICTIM [LOOK] [LINE]: Fatality training in a window, with sound, for who watches; the second fatality is chosen, or line LINE of the list, counted from 0, Tab plays it again. The music is at 15%, as João asked. Saves apart from the player's own.
cd ${0:A:h}/../..; unset SDL_AUDIODRIVER; mkdir -p runs/saves
I="20:-"; for ((k=0;k<${4:-1};k++)); do I="$I,$((400+k*30)):t,$((406+k*30)):-"; done
MKD_NO_FLIES=1 MKD_MUSIC=15 MKD_SAVES=$PWD/runs/saves exec ./scorpion --fatality --size 1280x720 --fight "#$1" $2 ${3:+--looks} $3 --input "$I,600:i,606:-"
