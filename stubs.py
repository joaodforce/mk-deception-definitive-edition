"""Writes placeholders for the parts of the game that are not ported yet.
A function that is reached prints its name and stops; data starts as zeros."""
import glob, json, os, re, subprocess, sys
objects = sorted(glob.glob(sys.argv[1] + '/*.o'))
objects = [o for o in objects if not o.endswith('/stubs.o')]
windows, android = os.environ.get('TARGET') == 'windows', os.environ.get('TARGET') == 'android'; KIT = os.environ.get('MKD_KIT') and not windows       # on Windows the builder can link, as build.sh does
def words(v): return json.loads(v) if v.startswith('[') else v.split()
def link(*more): return subprocess.run([*words(os.environ.get('CC', 'clang')), *objects, '-o', sys.argv[1] + '/unfinished.exe' if windows else '/dev/null', *words(os.environ['LIBS']), *more], capture_output=True, text=True, errors='replace').stderr
if KIT: said = ''        # the builder has no system to link with; it names what the system has
elif android: said = link('-Wl,--error-limit=0')
elif not windows: said = link('-Wl,-undefined,error', '-fsanitize=address')
else:
    said = link('-Wl,--error-limit=0')      # LLVM's linker; GNU's has no limit and does not know the word
    if 'symbol: ' not in said: said = link()
def symbols(files):
    """What Android's objects have and want, by the one tool that the builder has on Windows too."""
    said = subprocess.run([os.environ['OBJDUMP'], '-t', *files], capture_output=True, text=True, check=True, errors='replace').stdout
    return re.findall(r'(?m)^[0-9a-f]{16} (.{7}) (\S+)\s+[0-9a-f]+ +(?:\.\w+ )?(\S+)$', said)
missing = set(re.findall(r"undefined (?:reference to `|symbol: )([^'\n]+)", said) if windows or android else re.findall(r'^  "_([^"]+)", referenced from', said, re.M))
if KIT:
    known, wanted = set(open(os.environ['MKD_KNOWN']).read().split()), set()
    if android:
        for flags, part, name in symbols(objects):
            if part != '*UND*': known.update([name] if flags[0] != 'l' else [])
            elif 'w' not in flags: wanted.add(name)
    else:
        for line in subprocess.run([os.environ['NM'], '-g', *objects], capture_output=True, text=True, check=True).stdout.splitlines():
            p = line.split()
            if len(p) == 2 and p[0] == 'U': wanted.add(p[1])
            elif len(p) == 3: known.add(p[2])
    if android: missing = {n for n in wanted - known if not n.startswith('SDL_') and not re.match(r'game_(data|bss)_(from|to)$|__(start|stop)_', n)}         # the linker makes these, by android/game.ld
    else: missing = {n[1:] for n in wanted - known if not n.startswith(('_SDL_', '_objc_msgSend$', '__mh_execute_header', '___dso_handle'))}
missing = sorted(missing)
if KIT:       # names like these are the system's, never the game's: a placeholder would only stop the game later
    lost = [n for n in missing if n.startswith('__') and (android or not n.startswith('___'))]
    if lost: sys.exit('the builder does not know these of the system: ' + ' '.join(lost))
calls = set()
if windows:
    called = False
    for line in subprocess.run([os.environ.get('OBJDUMP', 'objdump'), '-dr', '--no-show-raw-insn', *objects], capture_output=True, text=True).stdout.splitlines():
        if 'REL32' in line and called: calls.add(re.split(r'[-+]0x', line.split()[-1])[0])
        elif 'REL' not in line: called = re.search(r'\b(call|jmp)q?\b', line) is not None
else:
    for line in subprocess.run([os.environ.get('OBJDUMP') or 'objdump', '-r', *objects], capture_output=True, text=True).stdout.splitlines():
        p = line.split()
        if android and len(p) == 3 and p[1] in ('R_AARCH64_CALL26', 'R_AARCH64_JUMP26'): calls.add(p[2].split('+')[0])
        elif len(p) == 3 and 'BRANCH26' in p[1]: calls.add(p[2].lstrip('_') if p[2].startswith('__') is False else p[2][1:])
print('''#include <stdio.h>
#include <stdlib.h>
#ifdef __x86_64__
#define FLOAT_IS_ZERO() __asm__ volatile("xorps %%xmm0, %%xmm0" ::: "xmm0")
#define FLOAT_IS_MINUS_ONE() __asm__ volatile("movl $0xbf800000, %%eax\\n\\tmovd %%eax, %%xmm0" ::: "eax", "xmm0")
#else
#define FLOAT_IS_ZERO() __asm__ volatile("movi d0, #0" ::: "d0")
#define FLOAT_IS_MINUS_ONE() __asm__ volatile("fmov s0, #-1.0" ::: "d0")
#endif
/* While an arena's script runs, a missing part is only reported, once. */
int native_missing_ok;
static long missing(const char* name, int* told, int process) {
    if (!native_missing_ok || !*told) fprintf(stderr, "not ported yet: %s\\n", name);
    if (!native_missing_ok) abort();
    *told = 1;
    /* a missing process ends itself at once; anything else answers 0 */
    if (process) FLOAT_IS_MINUS_ONE(); else FLOAT_IS_ZERO();
    return 0;
}''')
# Not needed in a fight: training mode's and Konquest's bookkeeping, a debug clock, the ladder, the Krypt's
# wagers, the attract mode's pages, and drawing set-up that our own renderer replaces. They answer 0 without a word.
quiet = re.compile('trial_|get_konquest_|get_ladder_position$|debug_get_usec_timer$|init_shadow_system$|SetupShadowPlayerPipeline$|update_camera_facing_matrix$|ck_restore_kiddy$|atm_reset_current_page$|update_fog_render_states$|set_render_state$')
for name in missing:
    if name == 'native_missing_ok': continue
    if quiet.match(name) and name in calls: print(f'long {name}(void) {{ FLOAT_IS_ZERO(); return 0; }}')
    elif name in calls or re.match(r'v?destroy_|p_|update_', name): print(f'long {name}(void) {{ static int told; return missing("{name}", &told, {int(name.startswith("p_"))}); }}')
    else: print(f'_Alignas(16) char {name}[65536];')
# What our own code calls has to be there: a function that got lost from it is a mistake, not a part to be ported
own = [o for o in objects if os.path.basename(o).startswith('src_')]
if windows: said = subprocess.run([os.environ.get('OBJDUMP') or 'objdump', '-t', *own], capture_output=True, text=True, errors='replace').stdout; wanted = set(re.findall(r'\(sec  0\).*\(scl   2\).* 0x0+ (\w+)', said))
elif KIT and android: wanted = {name for _, part, name in symbols(own) if part == '*UND*'}
else: said = subprocess.run([os.environ.get('NM') or 'nm', '-u', '-A', *own], capture_output=True, text=True, errors='replace').stdout; wanted = set(re.findall(r'\bU _?(\w+)', said)) | set(re.findall(r': _(\w+)$', said, re.M))
if own and not wanted: sys.exit('what our own code calls cannot be read')
lost = sorted(wanted & calls & set(missing))        # data stays zeros, as always
if lost: sys.stderr.write('MISSING FROM OUR OWN CODE: ' + ', '.join(lost) + '\n')
sys.stderr.write(f'{len(missing)} placeholders\n')
if lost: sys.exit(1)
