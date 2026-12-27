#!/bin/zsh
# show.sh FIGHTER VICTIM: Fatality training in a window, with sound, for who watches; the second fatality is chosen, Tab plays it again. Saves apart from the player's own.
cd ${0:A:h}/../..; unset SDL_AUDIODRIVER; mkdir -p runs/saves
MKD_SAVES=$PWD/runs/saves exec ./scorpion --fatality --size 1280x720 --fight "#$1" $2 --input "20:-,400:t,406:-,600:i,606:-"
