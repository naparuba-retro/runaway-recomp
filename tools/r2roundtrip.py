"""Save/load round trip in every chapter: save in play, restart the game, load that slot, compare.
  python -I tools/r2roundtrip.py CHAPTER...        (writes new save slots)"""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/')
import glob, os, subprocess, sys, time
ARGS = [int(a) for a in sys.argv[1:]]
exec(open((_REPO + '/tools/r2explore.py'), encoding='utf-8').read().split("\nif __name__ ==")[0])
BASH = 'C:/Program Files/Git/bin/bash.exe'
newest = lambda: max((int(p[-3:]) for p in glob.glob(GAME + '/SAVEGAME/SAVEGAME.[0-9]*')), default=0)


def snapshot():
    return (u16(0xfdb7b6), u8(0x60945c), inventory())


def menu_click(x, y, wait):
    ctl('click', x, y); time.sleep(wait)


for ch in ARGS:
    try:
        start(ch); settle()
        before = snapshot(); old = newest()
        shot(EX + 'rt%d_saved.png' % ch)
        subprocess.run([BASH, OUT + 'save.sh'], capture_output=True, timeout=200)
        slot = newest()
        if slot == old: log('ROUNDTRIP chapter', ch, ': no save file written'); continue
        other = 1 if ch != 1 else 2
        start(other); settle()
        if u8(0xfdb7d8) == 1: ctl('key', 'esc'); time.sleep(4)
        ctl('move', 500, 300); time.sleep(1); ctl('move', 675, 40); time.sleep(3)
        menu_click(675, 40, 5); menu_click(150, 384, 6)
        pos = (440 + 228 * ((slot - 1) % 3), 600)      # the list scrolls by rows: the newest is on the bottom one
        shot(EX + 'rt%d_list.png' % ch)
        menu_click(*pos, 8); menu_click(*pos, 15)
        settle(90)
        after = snapshot(); shot(EX + 'rt%d_loaded.png' % ch)
        log('ROUNDTRIP chapter', ch, 'slot', slot, 'OK' if after == before else 'DIFFERENT', 'saved', before, 'loaded', after, 'alive', alive())
    except BaseException as e:
        log('ROUNDTRIP chapter', ch, 'DIED', repr(e)); keep('roundtrip%d' % ch)
ctl('stop')
for f in ('DDraw.dll', 'D3DImm.dll', 'dgVoodoo.conf'):
    try: os.remove(os.path.join(GAME, f))
    except OSError: pass
log('roundtrip end; crashes kept:', crashes)
