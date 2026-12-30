"""Évalue les astuces de Runaway 1 sur mes sauvegardes (python -I test_r1.py [2]) : ce que le carnet afficherait."""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
JEU = int(sys.argv[1]) if len(sys.argv) > 1 else 1
if JEU == 1:
    import save_r1 as s
    NUMS, chapitre = range(6, 61), s.chapitre
else:
    import save_r2 as s
    NUMS = [n for n in range(2, 142) if not (10 <= n <= 14 or 25 <= n <= 32)]     # hors sauts et explorations
    chapitre = lambda n: 1 if n < 10 else 2 if n < 65 else 3 if n < 83 else 4 if n < 99 else 5 if n < 130 else 6

base = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'r%d' % JEU)
lire = lambda f: json.load(open(base + '/' + f, encoding='utf-8'))
cles = lire('cles.json')


def vrai(c, inv):
    if c is None: return False
    if isinstance(c, str): return cles[c]['id'] in inv
    if 'non' in c: return not vrai(c['non'], inv)
    k, v = next(iter(c.items()))
    return (all if k == 'tous' else any)(vrai(x, inv) for x in v)


def ouvertes(n):
    ch = chapitre(n); inv = s.Save(n).inventaire()
    E = lire('chapitre%d.json' % ch)['etapes']
    faites = {e['id'] for e in E if vrai(e['fait'], inv)}
    for e in reversed(E):                       # règle 1 : une étape suivante faite
        if e['id'] in faites: faites.update(e['apres'])
    return ch, [e['id'] for e in E if e['id'] not in faites and set(e['apres']) <= faites]


if __name__ == '__main__':
    avant = {}
    for n in NUMS:
        ch, o = ouvertes(n)
        ordre = [e['id'] for e in lire('chapitre%d.json' % ch)['etapes']]
        r = min((ordre.index(x) for x in o), default=len(ordre))
        print(n, ch, ' '.join(o), '   <-- RECUL' if r < avant.get(ch, 0) else '')
        avant[ch] = max(r, avant.get(ch, 0))
