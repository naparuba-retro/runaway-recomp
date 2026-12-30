# Times every sound stream of a running game during the phone call of chapter 2 (save 7).
#   play.py run [orig] ; voices.py OUT.txt [seconds]
# To time the original, start it with ORIG_SHOW=1: fully off screen its display calls block and the pauses come out wrong.
# One line per change of a stream channel (8 channels of 62 bytes at 0x67bf00): time, channel, state, file position, block size.
import struct, subprocess, sys, time

src = open(__file__.replace('voices.py', 'play.py'), encoding='utf-8').read()
exec(src[:src.rstrip().rindex('\n')])

out, secs = sys.argv[1], float(sys.argv[2]) if len(sys.argv) > 2 else 100
here = __file__.replace('voices.py', 'play.py')
subprocess.run([sys.executable, '-I', here, 'do', 'load 7; sleep 8; idle; click 990 330; sleep 10; idle; click 990 330; sleep 10; idle'], check=True)
g = Game()
if not g.act(10, 2): sys.exit('could not use the phone')
start, last = time.time(), [None] * 8
# with "stacks": what the main thread is inside of while a stream is silent, against while one plays
stacks = {'silent': {}, 'playing': {}} if 'stacks' in sys.argv else None
if stacks is not None:
    k32.OpenThread.restype = W.HANDLE
    tid = u32.GetWindowThreadProcessId(g.hwnd, None)
    th = k32.OpenThread(0x1FFFFF, False, tid)

    def sample(kind):
        ctx = (ctypes.c_ubyte * 716)(); struct.pack_into('<I', ctx, 0, 0x1000B)
        k32.Wow64SuspendThread(th); k32.Wow64GetThreadContext(th, ctx)
        c = bytes(ctx); esp, eip = struct.unpack_from('<I', c, 0xC4)[0], struct.unpack_from('<I', c, 0xB8)[0]
        raw = g.rd(esp & ~3, 8192) or b''
        k32.ResumeThread(th)
        seen = set()
        for v in (eip,) + struct.unpack('<%dI' % (len(raw) // 4), raw):
            if 0x402000 <= v < 0x5a6000 or 0x20001000 <= v < 0x20320000:
                b = g.rd(v - 6, 6)
                if v == eip or b[1] == 0xe8 or (b[4] == 0xff and 0xd0 <= b[5] <= 0xd7) or (b[0] == 0xff and b[1] == 0x15): seen.add(v)
        stacks[kind]['n'] = stacks[kind].get('n', 0) + 1
        for v in seen: stacks[kind][v] = stacks[kind].get(v, 0) + 1
seen_v = None
with open(out, 'w') as f:
    while time.time() - start < secs:
        data = g.rd(0x67bf00, 8 * 62)
        # the game's own "a line is being said" flag and what ends it
        v = (g.u8(0x6d62d0), g.u8(0x5c32cf), g.u8(0x902fb4), g.u8(0x8fe980), g.u8(0xa35fa3), g.u8(0x74fd13), g.u8(0x9d4caf))
        if v != seen_v:
            seen_v = v
            f.write('%.2f v %s\n' % (time.time() - start, ' '.join(map(str, v))))
        for i in range(8):
            e = data[i * 62:(i + 1) * 62]
            state, size, position = e[0x1c], struct.unpack_from('<I', e, 4)[0], struct.unpack_from('<I', e, 0x14)[0]
            key = (state, position)
            if key != last[i]:
                last[i] = key
                f.write('%.2f %d %d %d %d\n' % (time.time() - start, i, state, position, size))
        if stacks is not None and 6 < time.time() - start:
            sample('playing' if any(data[i * 62 + 0x1c] for i in (3, 4, 5)) else 'silent')
        time.sleep(0.01)
if stacks is not None:
    import json
    open(out + '.stacks', 'w').write(json.dumps(stacks))
print('done')
