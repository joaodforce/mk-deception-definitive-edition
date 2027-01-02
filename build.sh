#!/bin/zsh
# Compile the game and RenderWare sources, for a Mac or for Windows. For an Apple TV, iPhone or iPad, and for Android, apple-tv/build.sh, ios/build.sh and android/build.sh call this.
cd ${0:A:h}; PIC=(); DATA=${DATA:-data}; INC=(${=INC:-})
if [[ -e $DATA/gamecube || ${LIST:-} = gamecube ]]; then export DISC=MKD_GAMECUBE OBJ=${OBJ:-obj}-gamecube; else export DISC=MKD_PS2 OBJ=${OBJ:-obj}; fi     # whose files setup.py found
[[ $OSTYPE = (msys|cygwin)* ]] && TARGET=${TARGET:-windows}
export TARGET=${TARGET:-mac} CC=${CC:-clang} LIBS OBJDUMP
if [[ $TARGET = windows ]]; then       # in MSYS2's CLANG64 shell, or from elsewhere with CC for Windows and SDL's MinGW folder in WINSDL
  OBJ+=-windows; OUT=${OUT:-scorpion.exe}; OBJDUMP=${OBJDUMP:-llvm-objdump}; WINFLAGS=(-mno-ms-bitfields -mno-stack-arg-probe -D__USE_MINGW_ANSI_STDIO=1)
  if [[ -n ${WINSDL:-} ]]; then SDLFLAGS=-I$WINSDL/include; LIBS="-L$WINSDL/lib -lSDL3"; else SDLFLAGS=$(pkg-config --cflags sdl3); LIBS=$(pkg-config --libs sdl3); fi
  if (( $+commands[windres] )); then WINDRES=${WINDRES:-windres}; else WINDRES=${WINDRES:-x86_64-w64-mingw32-windres}; fi
  LIBS+=" -Wl,--image-base=0x400000,--dynamicbase,--disable-high-entropy-va -Xlinker --stack=8388608,8388608 -mwindows -lws2_32 -liphlpapi -ladvapi32"       # every address in 32 bits, see compat/runtime/wide.h; the whole stack is there from the start, because without probes a function with much on it steps over the page that makes it grow
elif [[ $TARGET = appletv ]]; then       # only the objects: Xcode links them, because it also signs the app
  if [[ -n ${MKD_SIMULATOR:-} ]]; then CC="xcrun -sdk appletvsimulator clang -target arm64-apple-tvos17.0-simulator"; OBJ+=-appletv-simulator
  else CC="xcrun -sdk appletvos clang -target arm64-apple-tvos17.0"; OBJ+=-appletv; fi; WINFLAGS=()
  SDLFLAGS=-F$TVSDL; LIBS="-F$TVSDL -framework SDL3 -framework CoreFoundation -framework Foundation -framework Security -framework TVServices -framework AVFoundation"      # stubs.py would make placeholders for what is not named here
elif [[ $TARGET = ios ]]; then       # the same for an iPhone or iPad
  if [[ -n ${MKD_SIMULATOR:-} ]]; then CC="xcrun -sdk iphonesimulator clang -target arm64-apple-ios15.0-simulator"; OBJ+=-ios-simulator
  else CC="xcrun -sdk iphoneos clang -target arm64-apple-ios15.0"; OBJ+=-ios; fi; WINFLAGS=()
  SDLFLAGS="-F$IOSSDL -DMKD_PHONE=1"; LIBS="-F$IOSSDL -framework SDL3 -framework CoreFoundation -framework Foundation -framework Metal -framework CoreGraphics -framework CoreText -framework CoreMotion"      # as for the Apple TV
elif [[ $TARGET = android ]]; then       # android/build.sh says where the NDK and SDL are
  CC="$NDK/bin/clang --target=aarch64-linux-android29"; OBJDUMP=$NDK/bin/llvm-objdump; export NM=$NDK/bin/llvm-nm; OBJ+=-android; PIC=(-fPIC); WINFLAGS=(-fPIC -fvisibility=hidden -fsigned-char)
  SDLFLAGS="-I$DROIDSDL/include -DMKD_PHONE=1"
  LIBS="-shared -L$DROIDSDL/lib -lSDL3 -landroid -llog -lm -ldl -Wl,-z,defs,-z,max-page-size=16384,-T,$PWD/android/game.ld,--build-id"
else SDLFLAGS=$(pkg-config --cflags sdl3); LIBS="$(pkg-config --libs sdl3) -Wl,-exported_symbol,_main -framework Foundation"; WINFLAGS=(); fi       # the game's own C++ new and delete must stay its own: seen from outside, they would replace the system's
[[ $TARGET = (windows|android) ]] || LIBS+=" -framework GameController -framework CoreHaptics"
[[ $TARGET = appletv ]] && LIBS+=" -lcompression"
if [[ -n ${MKD_ICLOUD:-} ]]; then OBJ+=-icloud; LIBS+=" -framework Foundation -framework CoreFoundation"; ICLOUD=(-DMKD_ICLOUD=1); else ICLOUD=(); fi     # saves are shared through iCloud; the app must be signed for it, see mac-app/
if [[ -n ${MKD_GAMECENTER:-} ]]; then OBJ+=-gamecenter; LIBS+=" -framework GameKit -framework Foundation"; [[ $TARGET = mac ]] && LIBS+=" -framework AppKit" || LIBS+=" -framework UIKit"; ICLOUD+=(-DMKD_GAMECENTER=1); fi      # friends are invited through Game Center; the app must be signed for it and registered with Apple, see docs/DECISIONS.md
[[ -n ${LIST:-} ]] && OBJ=tmp/list; mkdir -p $OBJ; SAN=${SAN:-}; SDL=$SDLFLAGS
[[ ${LIST:-} != libs ]] || { print -r -- $LIBS; exit; }
SAME=(-ffp-contract=off -fno-strict-float-cast-overflow); for f in sin cos tan atan atan2 asin acos pow; do SAME+=(-D$f=same_$f -D${f}f=same_${f}f); done      # the same numbers on every computer, see src/maths.c; and a float too large for a whole number becomes the largest there is, where ARM and Intel processors differ
failed=$OBJ/failed; : > $failed   # a file that fails must not be linked from its old object
F=(-c -g -O1 $=SAN $SAME -fcommon $WINFLAGS -std=gnu99 -fno-strict-aliasing -fms-extensions -fwrapv -Wno-everything -Wpointer-to-int-cast -Wvoid-pointer-to-int-cast -Wint-to-pointer-cast -Wint-to-void-pointer-cast -Wint-conversion -Wincompatible-pointer-types -Wimplicit-function-declaration -Wshorten-64-to-32 -Wno-error -Werror=fortify-source -ferror-limit=0 -Icompat $INC -Igeninclude/host -Isrc -Igame/include -Igame/extern/gameware/include -Igame/extern/sdk/include -Igeninclude -D$DISC=1 -DGW_RW_VERSION=0x36003 -DGW_PLATFORM_GCN -DVERSION_GQNE5D -DBUILD_VERSION=0 -DNDEBUG=1 -DMKD_NATIVE=1)
SKIP=(dl2drend dlbrkpt dlconvrt dldevice dlraster dlrendst dlsprite dltexdic dltextur dltoken effectPipesGcn gclights gcmorph gcpipe geomcond geominst ibuffer im3dpipe instancegeom instanceskin instanceworld multiTexGcn multiTexGcnData multiTexGcnPipe native nbtGen nodeDolphinSubmitNoLight nodeGameCubeAtomicAllInOne nodeGameCubeWorldSectorAllInOne setup skingcn skingcnasm skingcng skinmatrixblend skinplatform vbuffer vtxdesc vtxfmt wrldpipe osintf)
GW=(); for f in game/extern/gameware/src/*.c; do b=${f:t:r}; (( ${SKIP[(Ie)$b]} )) || GW+=($f); done
GAME=(game/src/runtime/{mk_proc,mk_pdata,mk_vtbl,mk_anim,mk_obj,mk_plugins,mk_struct,anims,utils,instance,mk_cmdscript,script_functions,hashtable,mtRand2,cam,mk_pebble,fonts,image}.c ${${(f)"$(print -l game/src/libmkparticle/*.c)"}:#(*/gc_*|*/texture_bridge.c|*/VM*)} game/src/runtime/{mk_particle,mk_render}.c game/src/game/pfxscript.c game/src/runtime/mk_fileinfo.c game/src/platform/{joy,io,fog}.c game/src/game/{plyr,switch,controller,moves,reactions,ejb,jab,weapon,projectile,blood,ai,pwrbar,ncs,game,fx,fatality,sound}.c game/src/game/bgnd.c game/src/game/constrain.c game/src/game/collision.c game/src/game/bgnd_jmt.c game/src/game/{bgnd_jtb,bgnd_mab,bgnd_nbc,mab,nbc}.c game/src/game/cloth.c game/src/game/jmt.c game/src/game/jdn.c game/src/math/*.c game/src/game/{pselect,menu,acb,ladder,attract,ending,plyrprofile,settings,memcard,mcardmsg,konquest,konquest_interior,konquest_items,konquest_nav,konquest_npc,konquest_save,konquest_time,nis,konquest_missions,mk_chess,krypt,minigames,pz_moves,pz_fatality,pz_fighters}.c game/src/platform/gcmcardmsg.c game/src/runtime/ctype.c game/src/mwScreenEngine/*.cpp game/src/mw/mwScreenEngineGlue.cpp game/src/movie/MkMovies.cpp)
[[ $DISC = MKD_GAMECUBE ]] && GAME+=(game/src/game/{sound_assets,sound_settings,sound_groups}.c)     # tables of its own; tools/sounds.py reads the PS2's
HOST=(src/main.c src/datafile.c src/words.c src/input.c src/haptics.c src/buttons.c src/maths.c src/rewind.c src/net.c src/udp.c src/center.c src/tailnet.c src/door.c src/stun.c src/diary.c src/online.c src/motornet.c src/cursor.c src/renderer.c src/msl.c src/savefile.c src/savesync.c src/cloud.c src/files.c src/movie_file.c src/movies.c src/windows_host.c)   # these see SDL and not the game headers
SRC=($GW $GAME ${${(f)"$(print -l src/*.c src/*.cpp)"}:|HOST})
SRC=(${SRC:#src/(snapshot|touch|touchart|android_host|tilt_android).c}); HOST+=(src/snapshot.c)
[[ $TARGET != android ]] || HOST+=(src/android_host.c src/tilt_android.c)
if [[ -n ${LIST:-} ]]; then for f in $SRC; do ./compile.sh $f $F; done; exit; fi      # only says what to run: builder/kit.py keeps it for players' computers, which have no shell for this
print -l $SRC | xargs -P 8 -I{} ./compile.sh {} $F

$=CC -c -g -O2 -fstack-protector-strong $=SAN $WINFLAGS third_party/monocypher/monocypher.c -o $OBJ/monocypher.o || echo monocypher >> $failed
for f in third_party/miniupnpc/src/*.c; do $=CC -c -g -O2 -w -fstack-protector-strong $=SAN $WINFLAGS -DMINIUPNP_STATICLIB -DMINIUPNPC_GET_SRC_ADDR -Ithird_party/miniupnpc/include -Ithird_party/miniupnpc/src $f -o $OBJ/upnp_${f:t:r}.o || echo $f >> $failed; done
for f in $HOST; do $=CC -c -g -O2 -fstack-protector-strong -ffp-contract=off $=SAN $WINFLAGS -Wall -Werror=fortify-source $=SDL -Isrc -Ithird_party -Ithird_party/miniupnpc/include -DMINIUPNP_STATICLIB -D$DISC=1 $ICLOUD $f -o $OBJ/src_${f:t:r}.o || { echo FAIL $f; echo $f >> $failed; }; done
[[ -z ${MKD_ICLOUD:-} ]] || $=CC -c -g -O2 -fobjc-arc -Wall $=SDL -Isrc src/icloud.m -o $OBJ/src_icloud.o || { echo FAIL icloud; echo icloud >> $failed; }
[[ $TARGET = (windows|android) ]] || $=CC -c -g -O2 -fobjc-arc -Wall -Isrc src/haptics_apple.m -o $OBJ/src_haptics_apple.o || { echo FAIL haptics_apple; echo haptics_apple >> $failed; }
[[ -z ${MKD_GAMECENTER:-} ]] || $=CC -c -g -O2 -fobjc-arc -Wall -Isrc src/center_apple.m -o $OBJ/src_center_apple.o || { echo FAIL center_apple; echo center_apple >> $failed; }
[[ $TARGET != appletv ]] || $=CC -c -g -O2 -fobjc-arc -Wall -Isrc src/topshelf.m -o $OBJ/src_topshelf.o || { echo FAIL topshelf; echo topshelf >> $failed; }
[[ $TARGET != (ios|android) ]] || for f in touch touchart; do $=CC -c -g -O2 -Wall $=SDL -Isrc src/$f.c -o $OBJ/src_$f.o || { echo FAIL $f; echo $f >> $failed; }; done
[[ $TARGET != ios ]] || $=CC -c -g -O2 -fobjc-arc -Wall $=SDL -Isrc src/tilt_apple.m -o $OBJ/src_tilt_apple.o || { echo FAIL tilt_apple; echo tilt_apple >> $failed; }
[[ $TARGET != ios ]] || $=CC -c -g -O2 -fobjc-arc -Wall -Isrc src/stay_apple.m -o $OBJ/src_stay_apple.o || { echo FAIL stay_apple; echo stay_apple >> $failed; }
[[ $TARGET != ios || -z ${MKD_SIMULATOR:-} ]] || $=CC -c -g -O2 -fobjc-arc -Wall ios/simulator.m -o $OBJ/src_simulator.o || { echo FAIL simulator; echo simulator >> $failed; }
if [[ -s $failed ]]; then echo "not linked"; exit 1; fi
grep -l "implicit-function\|int-conversion\|error:" $OBJ/*.log
python3 stubs.py $OBJ > $OBJ/stubs.c || { echo 'not linked: a function is missing'; exit 1; }
$=CC $=SAN -c -g -w -fno-builtin $PIC $OBJ/stubs.c -o $OBJ/stubs.o
if [[ $TARGET = (appletv|ios) || -n $ICLOUD ]]; then print -l $PWD/$OBJ/*.o > $OBJ/objects.txt; exit; fi
if [[ $TARGET = android ]]; then $=CC $OBJ/*.o -o $OUT $=LIBS; exit; fi
[[ -e icons/mkd.ico ]] || python3 tools/icon.py $DATA       # setup.py makes the icons; a copy set up before it did gets them here
if [[ $TARGET = windows ]]; then python3 tools/version.py "MK Deception" icons/mkd.ico > $OBJ/icon.rc; $=WINDRES $OBJ/icon.rc $OBJ/icon.o || exit 1; fi      # Explorer shows the first icon in a program, and its version in the properties; SDL gives it to the window
$=CC $=SAN $OBJ/*.o -o ${OUT:-scorpion} $=LIBS || exit 1
[[ $TARGET = windows || -n $SAN ]] || python3 tools/stage_pictures.py ${OUT:-scorpion}       # of Deadly Alliance's stages, if they are there
if [[ $TARGET = windows ]]; then       # what the program needs besides Windows goes next to it, so that it also starts with a double click
  if [[ -n ${WINSDL:-} ]]; then cp $WINSDL/bin/SDL3.dll ${OUT:h}/; else ldd $OUT | grep -i " $MINGW_PREFIX/" | while read -r name arrow file rest; do cp -u $file ${OUT:h}/; done; fi
fi
# Tailscale for playing over the internet is a program of its own, in Go. Without Go the game works, but has no line for it.
net=mkdnet; [[ $TARGET != windows ]] || net=mkdnet.exe
if [[ ! -e $net || -n $(find tailnet -name '*.go' -newer $net) ]]; then
  if ! command -v go > /dev/null; then echo "without Go there is no built-in Tailscale"; else echo "building the built-in Tailscale"; ./tailnet/build.sh ${${TARGET:#windows}:+mac}${(M)TARGET:#windows} || echo "no built-in Tailscale this time"; fi
fi
