"""Lit une sauvegarde de Runaway 1 sans lancer le jeu.  La correspondance « octet de la sauvegarde -> adresse
du jeu » est tirée de la fonction de chargement (FUN_00437e00, data/pid/decomp.c)."""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.dirname(_os.path.abspath(__file__)))).replace(chr(92), '/')
import re

SAVES = 'C:/Games/Runaway - A Road Adventure/SAVEGAME/'
BLOC, BASE = 49080, 0x83fe00            # vignette 0xbf40, nom 0x78, puis 100000 octets d'état


def correspondance():
    t = open((_REPO + '/data/pid/decomp.c'), encoding='latin1').read()
    f = next(x for x in re.split(r'(?m)^// ==== ', t) if x.startswith('FUN_00437e00'))
    m, src, dst = {}, None, None
    adr = lambda s: int(s, 16)
    largeur = {}
    for s in re.split(r'[;{}]', re.sub(r'\s+', ' ', f)):
        s = s.strip()
        if x := re.fullmatch(r'puVar2 = (?:\([^)]*\))?&DAT_(\w{8})', s): src = adr(x[1])
        elif x := re.fullmatch(r'puVar3 = (?:\([^)]*\))?&DAT_(\w{8})', s): dst = adr(x[1])
        elif x := re.match(r'for \(iVar1 = (\w+)$', s):
            n = int(x[1], 0) * 4
            for i in range(n): m[dst + i] = src + i
            src += n; dst += n
        elif x := re.search(r'\*\(undefined2 \*\)puVar3 = ', s):
            for i in range(2): m[dst + i] = src + i
        elif x := re.search(r'\*\(undefined1 \*\)puVar3 = ', s):
            m[dst] = src
        elif x := re.search(r'\*\(undefined1 \*\)\(\(int\)puVar3 \+ (\d)\)', s):
            m[dst + int(x[1])] = src + int(x[1])
        else:
            for x in re.finditer(r'_?DAT_(\w{8}) = _?DAT_(0083\w{4}|008[45]\w{4})', s):
                m[adr(x[1])] = adr(x[2])
    return m


MAP = correspondance()


class Save:
    def __init__(self, n):
        self.d = open(SAVES + 'SAVEGAME.%03d' % n, 'rb').read()

    def u8(self, a):
        s = MAP.get(a)
        return None if s is None else self.d[BLOC + s - BASE]

    def salle(self): return self.u8(0x6f62f8) + 256 * (self.u8(0x6f62f9) or 0)

    def inventaire(self):
        return [self.u8(0x809c41 + i) for i in range(min(self.u8(0x9dcd6a) or 0, 23))]


def noms(chapitre):
    """code d'objet -> nom, pour un chapitre (data/item_names_raw.json : une table par chapitre, code = clé + 1)"""
    import json
    t = list(json.load(open((_REPO + '/data/item_names_raw.json'), encoding='utf-8')).values())[chapitre - 1]
    return {int(k) + 1: v for k, v in t.items()}


def chapitre(n):
    """chapitre de mes sauvegardes (6 à 60) : bornes relevées pendant la partie complète"""
    return 2 if n < 13 else 3 if n < 20 else 4 if n < 35 else 5 if n < 41 else 6
