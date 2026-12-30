"""Lit une sauvegarde de Runaway 2 sans lancer le jeu.  La correspondance « octet de la sauvegarde -> adresse
du jeu » est tirée de la fonction de chargement (FUN_0043e890, runaway_r2/data/pid/decomp.c)."""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.dirname(_os.path.abspath(__file__)))).replace(chr(92), '/')
import re

SAVES = 'C:/Games/Runaway 2 - The Dream of the Turtle/SAVEGAME/'
BLOC, BASE = 0xbfcd, 0x1405600          # vignette 0xbf40, nom 0x8c, 1 octet, puis l'état


def correspondance():
    t = open((_REPO + '_r2' + '/data/pid/decomp.c'), encoding='latin1').read()
    f = next(x for x in re.split(r'(?m)^// ==== ', t) if x.startswith('FUN_0043e890'))
    m, src, dst = {}, None, None
    for s in re.split(r'[;{}]', re.sub(r'\s+', ' ', f)):
        s = s.strip()
        if x := re.fullmatch(r'puVar8 = (?:\([^)]*\))?&DAT_(\w{8})', s): src = int(x[1], 16)
        elif x := re.fullmatch(r'puVar10 = (?:\([^)]*\))?&DAT_(\w{8})', s): dst = int(x[1], 16)
        elif (x := re.match(r'for \(iVar3 = (\w+)$', s)) and src is not None and dst is not None:
            n = int(x[1], 0) * 4
            for i in range(n): m[dst + i] = src + i
            src += n; dst += n
        elif re.search(r'\*\(undefined2 \*\)puVar10 = ', s):
            for i in range(2): m[dst + i] = src + i
        elif re.search(r'\*\(undefined1 \*\)puVar10 = ', s): m[dst] = src
        elif x := re.search(r'\*\(undefined1 \*\)\(\(int\)puVar10 \+ (\d)\)', s): m[dst + int(x[1])] = src + int(x[1])
        else:
            for x in re.finditer(r'_?DAT_(\w{8}) = _?DAT_(014\w{5})', s):
                m[int(x[1], 16)] = int(x[2], 16)
    return m


MAP = correspondance()


class Save:
    def __init__(self, n):
        self.d = open(SAVES + 'SAVEGAME.%03d' % n, 'rb').read()

    def u8(self, a):
        s = MAP.get(a)
        return None if s is None else self.d[BLOC + s - BASE]

    def inventaire(self):
        return [self.u8(0x12b3141 + i) for i in range(min(self.u8(0x154af72) or 0, 40))]
