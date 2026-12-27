#!/bin/zsh
# clip.sh NAME WINNER KIND VICTIM UNTIL [FROM]: a video with sound, runs/clips/NAME.mp4
export SDL_AUDIODRIVER=dummy
name=$1; d=runs/t/clip-$name; mkdir -p $d runs/clips; f=${6:-1040}; rm -f $d/film; mkfifo $d/film
I="20:-"; for ((t=520;t<=1100;t+=40)); do I="$I,$t:1,$((t+4)):-"; done
ffmpeg -y -v error -f rawvideo -pix_fmt rgba -s 1280x720 -r 30 -i $d/film -c:v libx264 -preset fast -crf 23 -pix_fmt yuv420p $d/v.mp4 < /dev/null &
MKD_FILM=$d/film MKD_WAV=$d/s.wav MKD_CLOSE=1 MKD_WIN=0 MKD_FINISH=0,$3 ./scorpion --size 1280x720 --fight "$2" "$4" ${=ARENA:-} --run $5 --draw-from $f --every 2 --input "$I" --shot $d/p.png > $d/log 2>&1 || { echo "FAIL $name $?"; (: >> $d/film) & sleep 1; }
wait
grep -q "finish move" $d/log || echo "NO MOVE $name"
# until it goes black
end=$(ffmpeg -hide_banner -i $d/v.mp4 -vf "scale=320:-2,blackdetect=d=0.06:pix_th=0.04:pic_th=0.995" -an -f null - < /dev/null 2>&1 | grep -o "black_start:[0-9.]*" | cut -d: -f2 | awk '$1>8' | head -1)
ffmpeg -y -v error -i $d/v.mp4 -ss $(( f / 60.0 )) -i $d/s.wav -shortest ${end:+-t} ${end:-} -c:v copy -c:a aac -b:a 128k -movflags +faststart runs/clips/$name.mp4 < /dev/null
rm -f $d/film $d/v.mp4 $d/s.wav
echo $(ffprobe -v error -show_entries format=duration,size -of csv=p=0 runs/clips/$name.mp4) $name
