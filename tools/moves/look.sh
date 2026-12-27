#!/bin/zsh
# look.sh KIND FIGHTER VICTIM FROM EVERY UNTIL NAME [COLUMNS]: pictures of any finishing move, tiled into runs/t/NAME.jpg; BY=1 has player 2 do it
export SDL_AUDIODRIVER=dummy; b=${BY:-0}; [ $b = 0 ] && f=("#$2" $3) || f=($3 "#$2"); I="20:-"; for ((t=520;t<=1100;t+=40)); do I="$I,$t:1,$((t+4)):-"; done
d=runs/t/$7; rm -rf $d; mkdir -p $d
MKD_CLOSE=1 MKD_WIN=$b MKD_FINISH=$b,$1 timeout -k 2 80 ./scorpion --size 640x360 ${=ARENA:-} --fight $f[1] $f[2] --run $6 --draw-from $4 --every $5 --input "$I" --shot $d/p.png > $d/log 2>&1
python3 - $7 ${8:-8} <<'P'
import sys,glob
from PIL import Image,ImageDraw
n,c=sys.argv[1],int(sys.argv[2]); fs=sorted(glob.glob(f'runs/t/{n}/p-*.png')); w=1920//c; h=w*9//16
s=Image.new('RGB',(c*w,(len(fs)+c-1)//c*h)); d=ImageDraw.Draw(s)
for i,f in enumerate(fs): s.paste(Image.open(f).convert('RGB').resize((w,h)),(i%c*w,i//c*h)); d.text((i%c*w+4,i//c*h+4),f[-10:-4],fill='yellow')
s.save(f'runs/t/{n}.jpg',quality=88)
P
