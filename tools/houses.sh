#!/bin/zsh
# houses.sh save realm: into every house once, a picture of each
cd ${0:A:h}/..; o=$PWD/tmp/h_$2; rm -rf $o; mkdir -p $o; cp -Rc tmp/$1/saves $o/
fn=$(python3 -c "import json;print(','+','.join(json.load(open('$3/fns.json'))['$2'])+',')")
SDL_AUDIODRIVER=dummy MKD_SAVES=$o/saves MKD_PROFILE=0 MKD_HOUR=12 MKD_HOUSES=60 MKD_HOUSE_FN=$fn nice perl -e 'alarm shift; exec @ARGV' ${4:-55} ./scorpion --size 960x540 --screen 12 --run ${5:-1600} --draw-from 700 --every 40 --input 620:3,626:-,660:3,666:- --shot $o/k.png > $o/log 2>&1
echo $2 $? $(ls $o | wc -l); grep -E "^house|^houses" $o/log | head -8; grep -c "^trigger" $o/log
