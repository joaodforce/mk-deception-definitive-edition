"""Takes a picture of each of Deadly Alliance's stages and of the Katakombs for the arena choice, as the discs have none, and of the Monster, Liu Kang's ghost, Onaga and Moloch for the character select. build.sh runs this once the game can draw them.
   stage_pictures.py <the built program>"""
import glob, os, subprocess, sys
__file__ = os.path.abspath(__file__)
os.chdir(os.path.dirname(os.path.dirname(__file__)))
# whoever fights is not in the picture, but what glows round him would be, and so would Scorpion's spear
for stage in sorted(set(glob.glob('data/da_*.ssf') + glob.glob('data/katakombs.ssf')) - {'data/da_ladder.ssf', 'data/da_loading.ssf', 'data/da_endings.ssf', 'data/da_krypt.ssf'}):
    picture = stage[:-4] + '.png'
    if os.path.exists(picture) and os.path.getmtime(picture) > max(os.path.getmtime(f) for f in (stage, 'src/stages.c', __file__)): continue
    done = subprocess.run([os.path.abspath(sys.argv[1]), '--fight', 'sub-zero', 'sub-zero', '--arena', stage, '--run', '200', '--empty', '--deep-blacks', '--size', '512x384', '--shot', picture],
                          capture_output=True, env=dict(os.environ, SDL_AUDIODRIVER='dummy'))
    if done.returncode or not os.path.exists(picture): print('no picture of', stage, 'this time; it can still be chosen')
# before black and before white: src/outfits.c works out from the two what one sees through
BUST = '0,4,0.66,-27,-0.32'
for who, file, look, name, seen in (('scorpion', 'data/freak.ssf', '8,0', 'monster', BUST), ('liu kang', 'data/liukang_ghost.ssf', '10,0', 'ghost', BUST),
                                     ('onaga', 'data/dragonking.ssf', '0,0', 'onaga', '0,6,1.35,-27,-0.22'), ('onaga', 'data/dragonking.ssf', '0,0', 'onaga_face', '0,2.5,0.3,-30 0.1'),
                                     ('#56', 'data/mkda_moloch.ssf', '0,0', 'moloch', '0,6,1.05,-27,-0.42'), ('#56', 'data/mkda_moloch.ssf', '0,0', 'moloch_face', '0,2.5,0.36,-30 0.1')):
    for back, picture in enumerate((f'data/outfit_{name}.png', f'data/outfit_{name}_white.png')):
        if not os.path.exists(file) or os.path.exists(picture) and os.path.getmtime(picture) > os.path.getmtime(file): continue
        subprocess.run([os.path.abspath(sys.argv[1]), '--fight', who, 'sub-zero', '--looks', look, '--arena', 'data/yinyang.ssf', '--run', '440', '--alone', str(back), '--deep-blacks', '--size', '752x752', '--shot', picture],
                       capture_output=True, env=dict(os.environ, SDL_AUDIODRIVER='dummy', MKD_FACE=seen.split()[0], **{'MKD_FACE_ON': high for high in seen.split()[1:]}))
        if not os.path.exists(picture): print(f'no picture of the {name} this time; he can still be chosen')
