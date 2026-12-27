#!/bin/zsh
# sides.sh FIGHTER KIND [UNTIL]: one fatality won from the left and from the right, the second turned over, one row under the other: runs/t/sweep/FIGHTER_KIND.png. What is no mirror image shows
cd ${0:A:h}/../..; export SDL_AUDIODRIVER=dummy; n=$1_$2; R=$PWD/runs/t/sweep/$n; mkdir -p $R; rm -f "$R"/*.png(N); v=Mileena
I="20:-"; for ((t=520;t<=780;t+=40)); do I="$I,$t:B,$((t+4)):-"; done
for b in 0 1; do [ $b = 0 ] && f=("#$1" $v) || f=($v "#$1")
  MKD_NO_FLIES=1 MKD_CLOSE=1 MKD_WIN=$b MKD_FINISH=$b,$2 timeout 100 ./scorpion --arena data/da_temple.ssf --size 640x360 --fight $f[1] $f[2] --run ${3:-1720} --draw-from 830 --every 10 --input "${I//B/$((b+1))}" --shot $R/$b.png > $R/$b.log 2>&1 &
done; wait
python3 - $R <<'P'
import sys,glob
from PIL import Image,ImageDraw,ImageOps,ImageStat
R=sys.argv[1]; F=[sorted(glob.glob(f'{R}/{b}-*.png')) for b in (0,1)]
def first(fs):      # the first picture after the arena has gone dark: the scene begins there
    for i,f in enumerate(fs):
        if ImageStat.Stat(Image.open(f).convert('L').crop((0,0,640,120))).mean[0]<30: return i
    return 0
s=[first(f) for f in F]; n=min(len(F[0])-s[0],len(F[1])-s[1])//3; w,h=240,135; S=Image.new('RGB',(1920,-(-n//8)*(2*h+6))); d=ImageDraw.Draw(S)
for i in range(n):
    for b in (0,1):
        m=Image.open(F[b][s[b]+i*3]).convert('RGB').resize((w,h)); m=ImageOps.mirror(m) if b else m; x,y=i%8*w,i//8*(2*h+6)+b*h; S.paste(m,(x,y)); d.text((x+3,y+3),F[b][s[b]+i*3][-10:-4],fill='yellow')
S.save(R+'.png'); print(R.split('/')[-1],'start',F[0][s[0]][-8:-4],F[1][s[1]][-8:-4],n)
P
