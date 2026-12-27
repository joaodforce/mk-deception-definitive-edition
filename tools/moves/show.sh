#!/bin/zsh
# show.sh FIGHTER VICTIM [LOOK]: Fatality training in a window, with sound, for who watches; the second fatality is chosen, Tab plays it again. The music is at 15%, as João asked. Saves apart from the player's own.
cd ${0:A:h}/../..; unset SDL_AUDIODRIVER; mkdir -p runs/saves
MKD_NO_FLIES=1 MKD_MUSIC=15 MKD_SAVES=$PWD/runs/saves exec ./scorpion --fatality --size 1280x720 --fight "#$1" $2 ${3:+--looks} $3 --input "20:-,400:t,406:-,600:i,606:-"
