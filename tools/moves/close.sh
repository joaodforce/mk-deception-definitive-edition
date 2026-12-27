# close.sh KIND FIGHTER VICTIM FROM EVERY UNTIL NAME [X Y]: like look.sh, but sharp crops of a part of the picture, for looking at effects -> runs/t/NAME.jpg
cd ${0:h}/../..; export SDL_AUDIODRIVER=dummy; D=runs/t/$7; mkdir -p $D; I="20:-"; for ((t=520;t<=1100;t+=40)); do I="$I,$t:1,$((t+4)):-"; done
MKD_CLOSE=1 MKD_WIN=0 MKD_FINISH=0,$1 ./scorpion ${=ARENA} --size 1920x1080 --fight "#$2" $3 --run $6 --draw-from $4 --every $5 --input "$I" --shot $D/p.png >$D/log 2>&1
python3 - $D ${8:-560} ${9:-80} <<'P'
from PIL import Image
import glob, sys
d,x,y=sys.argv[1],int(sys.argv[2]),int(sys.argv[3]); f=sorted(glob.glob(d+'/p*.png')); s=Image.new('RGB',(2000,((len(f)+3)//4)*400))
for i,p in enumerate(f): s.paste(Image.open(p).convert('RGB').crop((x,y,x+600,y+480)).resize((500,400)),(i%4*500,i//4*400))
s.save(d+'.jpg',quality=90)
P
