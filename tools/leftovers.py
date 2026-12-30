"""Takes the setup's temporary files away. Windows refuses that while any program has one open, and a virus scanner may
look into a new disc image for a while. So we try again, and what stays goes away at the next build: a file that is only in
the way never stops one."""
import glob, os, shutil, time

def away(what, patience=20):
    """Deletes a file or a folder, if need be after some seconds. False if it is still there."""
    end = time.monotonic() + patience
    while True:
        try:
            if os.path.isdir(what) and not os.path.islink(what): shutil.rmtree(what)
            else: os.remove(what)
        except FileNotFoundError: pass
        except OSError as e:
            if os.name == 'nt' and time.monotonic() < end: time.sleep(0.5); continue
            print(f'{os.path.basename(what)} could not be deleted yet, the next build tries again: {e}', flush=True)
        if not os.path.lexists(what): return True
        if os.name != 'nt' or time.monotonic() >= end: shutil.rmtree(what, ignore_errors=True); return False        # all but what is held
        time.sleep(0.5)

def tidy(root):
    """What earlier setups left that were stopped or failed: the disc image in there can be over 4 GB."""
    for f in glob.glob(os.path.join(glob.escape(root), '.setup-*')): away(f, 2)
