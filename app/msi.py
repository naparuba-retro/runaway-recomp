"""msi: unpack a Windows Installer (.msi) package into a folder WITHOUT Windows Installer (msiexec leaves files in C:\\Windows\\Installer).
Reads the OLE2 container and the MSI tables (Directory, Component, File, Media) itself; the files inside the .cab next to the .msi are
extracted with expand.exe (a plain Windows tool that writes only where it is told) and moved to their installed layout (admin-image layout)."""
import os, re, shutil, struct
MIME = '0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz._'
def _ole_streams(data):
    hdr = data[:512]; assert hdr[:8] == b'\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1', 'not an OLE file'
    ssz = 1 << struct.unpack_from('<H', hdr, 30)[0]; msz = 1 << struct.unpack_from('<H', hdr, 32)[0]
    nfat, dir_start, cutoff, mf_start, nmf, dif_start, ndif = struct.unpack_from('<IIIIIII', hdr, 44)[0], struct.unpack_from('<I', hdr, 48)[0], struct.unpack_from('<I', hdr, 56)[0], struct.unpack_from('<I', hdr, 60)[0], struct.unpack_from('<I', hdr, 64)[0], struct.unpack_from('<I', hdr, 68)[0], struct.unpack_from('<I', hdr, 72)[0]
    difat = list(struct.unpack_from('<109I', hdr, 76)); s = dif_start
    while s < 0xfffffffa and ndif:
        blk = data[ssz + s * ssz:ssz + (s + 1) * ssz]; v = struct.unpack('<%dI' % (ssz // 4), blk); difat += list(v[:-1]); s = v[-1]; ndif -= 1
    fat = []
    for f in difat[:nfat]:
        if f < 0xfffffffa: fat += struct.unpack_from('<%dI' % (ssz // 4), data, ssz + f * ssz)
    def chain(start, table):
        out = []; s = start
        while s < 0xfffffffa: out.append(s); s = table[s]
        return out
    def read(start, size):
        return b''.join(data[ssz + c * ssz:ssz + (c + 1) * ssz] for c in chain(start, fat))[:size]
    d = read(dir_start, 1 << 30); ents = []
    for i in range(0, len(d), 128):
        e = d[i:i + 128]
        if len(e) < 128: break
        nl = struct.unpack_from('<H', e, 64)[0]; name = e[:max(nl - 2, 0)].decode('utf-16-le', 'replace')
        ents.append((name, e[66], struct.unpack_from('<I', e, 116)[0], struct.unpack_from('<Q', e, 120)[0]))
    root = ents[0]; mini = read(root[2], root[3]); minifat = []
    if mf_start < 0xfffffffa:
        mfd = read(mf_start, 1 << 30); minifat = list(struct.unpack('<%dI' % (len(mfd) // 4), mfd))
    out = {}
    for name, typ, start, size in ents[1:]:
        if typ != 2: continue
        if size < cutoff: out[name] = b''.join(mini[c * msz:(c + 1) * msz] for c in chain(start, minifat))[:size]
        else: out[name] = read(start, size)
    return out
def _decode_name(n):
    o = ''
    for ch in n:
        c = ord(ch)
        if 0x3800 <= c < 0x4840:
            if c >= 0x4800: o += MIME[c - 0x4800]
            else: c -= 0x3800; o += MIME[c & 0x3f] + MIME[c >> 6]
        else: o += ch
    return o
class Msi:
    def __init__(self, path):
        raw = _ole_streams(open(path, 'rb').read()); self.streams = {}
        for k, v in raw.items():
            self.streams[('!' + _decode_name(k[1:])) if k[:1] == '\u4840' else _decode_name(k)] = v
        self._strings(); self._tables()
    def _strings(self):
        pool = self.streams['!_StringPool']; data = self.streams['!_StringData']
        cp = struct.unpack_from('<I', pool, 0)[0]; self.wide = bool(cp & 0x80000000); cp &= 0x7fffffff
        enc = 'cp%d' % cp if cp else 'cp1252'; self.strs = [''] ; pos = 0; i = 4; n = len(pool)
        while i + 4 <= n:
            ln, rc = struct.unpack_from('<HH', pool, i); i += 4
            if ln == 0 and rc != 0: raise RuntimeError('very long strings not supported')
            self.strs.append(data[pos:pos + ln].decode(enc, 'replace')); pos += ln
        self.sref = 3 if self.wide else 2
    def _s(self, b, o):
        v = int.from_bytes(b[o:o + self.sref], 'little'); return self.strs[v] if v < len(self.strs) else ''
    def _tables(self):
        names = [self.strs[v] for v in struct.unpack('<%dH' % (len(self.streams['!_Tables']) // 2), self.streams['!_Tables'])] if not self.wide else None
        if names is None: raise RuntimeError('long string refs not supported')
        c = self.streams['!_Columns']; n = len(c) // 8; self.cols = {}
        tab = struct.unpack_from('<%dH' % n, c, 0); num = struct.unpack_from('<%dH' % n, c, 2 * n); nam = struct.unpack_from('<%dH' % n, c, 4 * n); att = struct.unpack_from('<%dH' % n, c, 6 * n)
        for t, k, a, at in zip(tab, num, nam, att): self.cols.setdefault(self.strs[t], []).append((k, self.strs[a], at))
        for t in self.cols: self.cols[t].sort()
    def table(self, name):
        if name not in self.cols or '!' + name not in self.streams: return []
        cols = self.cols[name]; d = self.streams['!' + name]
        sizes = []
        for _, _, at in cols:
            if at & 0x0800: sizes.append(self.sref)
            else: sizes.append(4 if (at & 0xff) == 4 else 2)
        rowlen = sum(sizes); nrows = len(d) // rowlen if rowlen else 0; rows = [dict() for _ in range(nrows)]; off = 0
        for (_, cn, at), sz in zip(cols, sizes):
            for r in range(nrows):
                raw = int.from_bytes(d[off + r * sz:off + (r + 1) * sz], 'little')
                if at & 0x0800: rows[r][cn] = self.strs[raw] if raw < len(self.strs) else ''
                else: rows[r][cn] = (raw ^ (1 << (8 * sz - 1))) if raw else None
            off += nrows * sz
        return rows
def _short_long(s):
    return s.split('|')[-1]
def extract(msi_path, target, expand_exe, run):
    """Unpack msi_path (its .cab files next to it) into target. run(cmd) executes expand.exe in the app's redirected environment."""
    m = Msi(msi_path); base = os.path.dirname(msi_path)
    dirs = {r['Directory']: r for r in m.table('Directory')}; cache = {}
    def dpath(k):
        if k in cache: return cache[k]
        r = dirs[k]; par = r['Directory_Parent']; dd = _short_long(r['DefaultDir'].split(':')[0])
        if not par or par == k: p = target
        else: p = dpath(par) if dd in ('.', '') else dpath(par) + '/' + dd
        cache[k] = p; return p
    comp = {r['Component']: r['Directory_'] for r in m.table('Component')}
    files = m.table('File'); media = sorted(m.table('Media'), key=lambda r: r['LastSequence'])
    tmp = target + '/_cab_' + str(abs(hash(msi_path)) % 100000)
    for md in media:
        cab = md['Cabinet']
        if not cab or cab.startswith('#'): continue
        shutil.rmtree(tmp, ignore_errors=True); os.makedirs(tmp)
        run([expand_exe, os.path.join(base, cab).replace('/', chr(92)), '-F:*', tmp.replace('/', chr(92))])
        have = set(os.listdir(tmp))
        for f in files:
            if f['File'] not in have: continue
            dst = dpath(comp[f['Component_']]) + '/' + _short_long(f['FileName']); os.makedirs(os.path.dirname(dst), exist_ok=True)
            shutil.move(tmp + '/' + f['File'], dst)
        shutil.rmtree(tmp, ignore_errors=True)
