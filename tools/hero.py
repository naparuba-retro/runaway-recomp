"""Reader for the hero animation archive (Resource.001 + palette in Resource.000). Format notes:
Resource.001: 432 u32 block offsets (0 = unused). Block = 100 x 32-byte frame headers {u32 off, u32 nspans, u32 n2, u32 n3, anchors...}
then frame payloads at block+3200+off: nspans x {u16 x,u16 y,u16 count,count x u8 palette idx}, then a shading/mask section.
Palette: 256 RGB565 at Resource.000 offset 8884 (chapter 1 group)."""
import sys
from struct import unpack
R = 'C:/Games/Runaway - A Road Adventure/Resource/'
class Hero:
    def __init__(s, pal_off=8884):
        s.f = open(R + 'Resource.001', 'rb')
        s.tab = unpack('<432I', s.f.read(1728))
        r0 = open(R + 'Resource.000', 'rb'); r0.seek(pal_off); s.pal = unpack('<256H', r0.read(512))
        s.rgb = [(((v >> 11) & 31) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31) for v in s.pal]
    def headers(s, b):
        s.f.seek(s.tab[b]); h = s.f.read(3200); out = []
        for i in range(100):
            t = unpack('<8I', h[i*32:i*32+32])
            if i and t[1] == 0: break
            out.append(t)
        return out
    def spans(s, b, i):
        hs = s.headers(b); t = hs[i]
        end = hs[i+1][0] if i + 1 < len(hs) else None
        s.f.seek(s.tab[b] + 3200 + t[0]); d = s.f.read(90000)
        p = 0; out = []
        for _ in range(t[1]):
            if p + 6 > len(d): break
            x, y, c = unpack('<HHH', d[p:p+6]); out.append((x, y, d[p+6:p+6+c])); p += 6 + c
        return out
