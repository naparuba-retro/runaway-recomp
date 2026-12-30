"""Source des astuces de Runaway 3, chapitres 1 à 5 : python -I r3_textes.py écrit r3/ et les évalue sur les
inventaires relevés en jeu (le chapitre 6 est écrit à la main, on n'y touche pas).
Une étape : (id, apres, fait, titre, indice, piste, [gestes]) ; `fait` : clés d'objets, « | » ou, « & » et, « ! » sans."""
import json, os

NOMS = {
 'voiture': 'CLÉ DE VOITURE', 'lampe': 'LAMPE DE POCHE', 'urne_vide': 'URNE VIDE', 'urne_glace': 'URNE CONTENANT DE LA GLACE',
 'sangle': 'SANGLE', 'cle_grille': 'CLÉ DE LA GRILLE', 'panier': 'PANIER DE QUÊTE', 'notice': 'NOTICE DE MONTAGE DU CERCUEIL', 'lime': 'LIME',
 'bonbons': 'BONBONS À LA MENTHE', 'boite_imag': 'BOÎTE IMAGINAIRE', 'marqueur': 'MARQUEUR', 'ardoise': 'ARDOISE', 'bretelles': 'SANGLES ÉLASTIQUES',
 'cle': 'CLÉ', 'poids': 'POIDS DE LA BALANCE', 'carte': 'CARTE',
 'gants_boxe': 'GANTS DE BOXE', 'spatule': 'SPATULE', 'pince': 'PINCE COUPANTE', 'hamecon': 'HAMEÇON', 'enveloppe': 'ENVELOPPE', 'cles': 'CLÉS',
 'menottes': 'MENOTTES', 'pompe': 'POMPE', 'forceps': 'FORCEPS', 'barre': 'BARRE DE FER', 'photocopie': 'PHOTOCOPIE', 'kit': "KIT D'ÉPILATION POST-MORTEM",
 'grenade': 'GRENADE', 'epingle': 'ÉPINGLE À CRAVATE', 'seau': 'SEAU', 'jus': "BOUTEILLE DE JUS D'ORANGE",
}

CH = {}

CH[1] = [
 ('crypte', [], 'sangle|cle_grille|urne_vide', "Explorer le cimetière et la crypte",
  "Une vieille dame vous attend. Le sous-sol de la crypte cache des choses.", "Outils au pied d'une statue, urne près d'un tableau, et le coffre du corbillard.",
  ["Prenez le ruban sur la tombe et allez derrière la crypte.", "Parlez à Agatha, prenez la lampe torche.",
   "Au sous-sol, déplacez le tableau et prenez l'urne.", ("Fouillez le coffre du corbillard : la sangle.", 'sangle')]),
 ('chapelle', ['crypte'], 'cle_grille|panier', "Fouiller la chapelle",
  "Une trappe sous vos pieds, une boîte en hauteur.", "La boîte ne s'ouvre pas là-haut.",
  ["Soulevez le paillasson, ouvrez la trappe, prenez le gant.", ("Faites tomber la boîte et examinez-la : une clé.", 'cle_grille'),
   "Ouvrez la grille, prenez le panier et tirez la corde."]),
 ('atelier', ['chapelle'], 'lime', "Visiter l'atelier",
  "Les cloches ont fait venir quelqu'un.", "Regardez dans ses outils.",
  [("Parlez à Luanne : vous obtenez la notice.", 'notice'), "Prenez la lime."]),
 ('fin', ['atelier'], None, "Se débarrasser de Luanne et libérer Brian",
  "Luanne ne comprend pas sa notice. Agatha a besoin d'un Suédois et d'énergies positives.",
  "Lampe sur le livre de la chapelle ; un gant d'eau, un réfrigérateur et une urne pour le câble.",
  ["Gant rempli d'eau au réfrigérateur ; videz les cendres dans la boîte et reprenez le gant avec l'urne.",
   "Éclairez le livre de la chapelle avec la torche, puis utilisez la notice dessus.", "Refroidissez le câble au sous-sol avec l'urne glacée.",
   "Rappelez la notice à Agatha, donnez la traduction à Luanne et prenez la scie.", "À l'entrée du cimetière, prenez le cric ; redressez la statue derrière la crypte.",
   "Limez le bloc au fond du tunnel, attachez les deux sangles.", "Fabriquez l'outil avec scie et panier, coupez le câble.", "Brisez le mur avec le piquet."]),
]

CH[2] = [
 ('chambre', [], 'boite_imag|bretelles|cle|poids', "Faire connaissance avec les lieux",
  "Votre voisin de chambre a une imagination utile.", "Fouillez votre lit, puis parlez de la bouche d'aération.",
  ["Parlez à Gabbo et à Ernie.", ("Sous l'oreiller : couteau et bonbons.", 'bonbons'), "Essayez l'aération puis demandez à Marcelo ; obtenez la boîte imaginaire."]),
 ('recreation', ['chambre'], 'bretelles|cle|poids', "Fabriquer des bretelles",
  "La salle de récréation regorge de fournitures et de passagers.", "Un conducteur veut aller quelque part : faites-lui de la compagnie.",
  ["Prenez marqueur, clips, ardoise et bougies.", "Donnez un bonbon à Hollister.", ("Écrivez « Rancho Cucamonga » sur une ardoise et échangez-la avec celle de M. Gentil.", 'marqueur'),
   "Coupez les sangles de sa valise et assemblez-les aux clips."]),
 ('casino', ['recreation'], 'poids|carte', "Entrer au casino",
  "Marcelo passe partout, bien équipé.", "Donnez-lui sa boîte avec les bretelles.",
  ["Confiez la boîte imaginaire à Marcelo.", ("Prenez le poids de la balance et le tube en plastique.", 'poids'),
   "Essayez la conduite d'aération, puis prévenez Gabbo."]),
 ('fin', ['casino'], None, "Trouver la carte des conduits",
  "Il faut faire venir le réparateur.", "Un radiateur, un voisin qui crie, un tableau de photos.",
  ["Tapez sur le radiateur pendant que Quickle râle.", "Gribouillez la photo d'Ernie au marqueur.", "Profitez-en pour fouiller la boîte à outils."]),
]

CH[3] = [
 ('cabane', [], 'gants_boxe&pince|cles', "Fouiller la cabane et ses abords",
  "Regardez partout : bibliothèque, cuisine, dessous du pont.", "Trois objets : des gants, un ustensile, un outil coupant.",
  [("Prenez les gants de boxe près de l'entrée.", 'gants_boxe'), ("Côté cuisine, prenez la spatule.", 'spatule'),
   ("Sous le pont : la pince coupante.", 'pince')]),
 ('cles', ['cabane'], 'cles', "Récupérer les clés",
  "Bennett les a, puis elles filent sous le meuble.", "Un hameçon pour les pêcher.",
  [("Sur le porche, coupez un hameçon.", 'hamecon'), "Parlez au docteur Bennett jusqu'aux clés.",
   ("Avec la spatule, sortez l'enveloppe, puis pêchez les clés.", 'enveloppe')]),
 ('fin', ['cles'], None, "Éloigner Bennett, convaincre le shérif et trouver l'ordinateur",
  "La remise est maintenant ouverte. Un trophée à l'étage porte quelque chose.", "Un surnom au dos d'un médaillon, puis des bâtonnets au fond d'un puits.",
  ["Dans la remise, prenez lunettes de plongée et corde.", "Lisez l'enveloppe avec les lunettes et parlez-en à Bennett.",
   "À l'étage : médaillon, arc et flèche.", "Recomposez le dernier numéro, appelez Bennett : « Nounourschou ». Redites-le au shérif.",
   "Dans la salle de bain, prenez les bâtonnets ; jetez-les dans le puits.", "Flèche et corde : repêchez la botte, l'ordinateur est dedans.",
   "Branchez-le à l'étage ; le mot de passe se lit sur les gants avec les lunettes : « Ouragan »."]),
]

CH[4] = [
 ('materiel', [], 'barre|photocopie|kit', "Réunir le matériel",
  "Les conduits mènent à la morgue, et au-delà à une piscine vide.", "Sortir de la piscine demande un trampoline.",
  ["Prenez le stylo en parlant à Gabbo du tatouage.", ("À la morgue : bol, pompe et menottes.", 'pompe'),
   ("Dans la piscine : tuyau et forceps, puis la barre de fer dans le deuxième trou.", 'forceps'),
   "Décollez le meuble avec la barre et fixez le tuyau."]),
 ('fin', ['materiel'], None, "Faire de Kurgan un Brian, puis partir",
  "Consultez le mannequin de l'inventaire : cinq retouches, puis une évasion.", "Café de Bennett, photocopieuse, incinérateur, grille.",
  ["Pompe et tube : videz le café de Bennett pour échanger les dossiers.", "Coupez l'ongle au couteau.",
   ("Photocopiez vos fesses et recopiez le tatouage.", 'photocopie'), ("Bol et bougies à l'incinérateur, puis épilez.", 'kit'),
   "Barre de fer sur la trappe devant le corps.", "Menottes et barre sur la grille, forceps sur le câble.",
   "Questionnez le docteur Reboot (« …morts », « …d'un choc électrique violent »), puis échangez les jetons contre le taser d'Ernie."]),
]

CH[5] = [
 ('ruelle', [], 'grenade|epingle|seau', "Sortir de la ruelle",
  "Cherchez une issue sur le côté.", "Une échelle.", ["Allez à droite et grimpez à l'échelle.", "Pendant l'hypnose, épuisez tous les sujets."]),
 ('camp', ['ruelle'], 'epingle|seau', "Mettre la trantonite à l'abri",
  "Il faut un emballage discret et un porteur.", "Une noix de coco, une colle, et le soldat O'Connor.",
  ["Prenez la trantonite, parlez à O'Connor, fouillez les caisses.", "Coupez la noix de coco, cachez-y la pierre, recollez, confiez-la à O'Connor.",
   "Grenade sur le boîtier puis sur l'ordinateur, et téléphonez."]),
 ('fin', ['camp'], None, "Préparer une ruse depuis la fenêtre",
  "La bibliothèque et le panier fournissent le matériel.", "Un seau garni et une écharpe repassée.",
  [("Prenez jus d'orange, fer et seau, puis l'écharpe.", 'seau'), "Jus dans le seau, fer sur l'écharpe.", "Utilisez le seau sur la fenêtre."]),
]

# inventaires relevés en jeu : sauvegarde -> (chapitre, noms)
_A = "JETONS DE CASINO,ENTONNOIR,FLEUR IMAGINAIRE,COUTEAU DE COMBAT,BONBONS À LA MENTHE"
_K = _A + ",PILULE,ARDOISE,CLIPS GÉANTS,CLÉ,POIDS DE LA BALANCE,CARTE,LAMPE DE POCHE,CADAVRE DE KURGAN,STYLO D'ARTISTE,MENOTTES,POMPE,FORCEPS,BARRE DE FER"
RELEVES = {
 1: (1, "CLÉ DE VOITURE,TÉLÉPHONE"),
 2: (1, "CLÉ DE VOITURE,TÉLÉPHONE,LAMPE DE POCHE,URNE VIDE,SANGLE,BOÎTE EN BOIS REMPLIE DE CENDRES,CLÉ DE LA GRILLE,PANIER DE QUÊTE,NOTICE DE MONTAGE DU CERCUEIL,LIME"),
 3: (1, "CLÉ DE VOITURE,TÉLÉPHONE,LAMPE DE POCHE,URNE CONTENANT DE LA GLACE,SANGLE,CLÉ DE LA GRILLE,LIME"),
 5: (2, _A + ",BOÎTE IMAGINAIRE"),
 6: (2, _A + ",BOÎTE IMAGINAIRE,PILULE,CLIPS GÉANTS,ARDOISE,MARQUEUR,SANGLES ÉLASTIQUES"),
 7: (2, _A + ",PILULE,CLIPS GÉANTS,ARDOISE,BOUGIES,MARQUEUR,CLÉ"),
 9: (3, "TÉLÉPHONE PORTABLE,NOTE"),
 10: (3, "TÉLÉPHONE PORTABLE,NOTE,GANTS DE BOXE,SPATULE,PINCE COUPANTE,HAMEÇON,ENVELOPPE,CLÉS"),
 12: (4, _K), 13: (4, _K + ",PHOTOCOPIE,BOUGIES"), 14: (4, _K + ",PHOTOCOPIE,KIT D'ÉPILATION POST-MORTEM"),
 16: (5, "ENTONNOIR"), 17: (5, "COUTEAU DE COMBAT,GRENADE,COUTEAU"), 19: (5, "MENOTTES,ÉPINGLE À CRAVATE"),
 20: (5, "MENOTTES,ÉPINGLE À CRAVATE,ÉCHARPE,FER À REPASSER,SEAU,BOUTEILLE DE JUS D'ORANGE"),
}

base = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'r3')
lire = lambda f: json.load(open(os.path.join(base, f), encoding='utf-8'))


def ecrire(f, data):
    open(os.path.join(base, f), 'w', encoding='utf-8', newline='\n').write(json.dumps(data, ensure_ascii=False, indent=2) + '\n')


def main():
    cles, objets = lire('cles.json'), lire('fr/objets.json')
    par_nom = {v: k for k, v in objets.items()}

    def cond(c):
        if c is None: return None
        def cle(t):
            n = NOMS[t.lstrip('!')]; k = par_nom.setdefault(n, 'a_' + t.lstrip('!'))
            objets[k] = n; cles['cles'][k] = {'type': 'objet'}
            return {'non': k} if t[0] == '!' else k
        ou = [{'tous': [cle(t) for t in a.split('&')]} if '&' in a else cle(a) for a in c.split('|')]
        return {'un': ou} if len(ou) > 1 else ou[0]

    for n, steps in CH.items():
        logic, texts = [], {}
        for i, apres, fait, titre, indice, piste, gestes in steps:
            g = [x if isinstance(x, tuple) else (x, None) for x in gestes]
            logic.append({'id': i, 'apres': apres, 'fait': cond(fait),
                          'reponse': [dict({'id': str(k)}, **({'fait': cond(f)} if f else {})) for k, (_, f) in enumerate(g, 1)]})
            texts[i] = {'titre': titre, 'indice': indice, 'piste': piste, 'reponse': {str(k): t for k, (t, _) in enumerate(g, 1)}}
        ecrire('chapitre%d.json' % n, {'jeu': 'runaway3', 'chapitre': n, 'etapes': logic})
        ecrire('fr/chapitre%d.json' % n, texts)
    ecrire('cles.json', cles)
    ecrire('fr/objets.json', objets)

    def vrai(c, inv):
        if c is None: return False
        if isinstance(c, str): return objets[c] in inv
        if 'non' in c: return not vrai(c['non'], inv)
        k, v = next(iter(c.items()))
        return (all if k == 'tous' else any)(vrai(x, inv) for x in v)

    for s, (n, noms) in RELEVES.items():
        inv = set(noms.split(',')); E = lire('chapitre%d.json' % n)['etapes']
        faites = {e['id'] for e in E if vrai(e['fait'], inv)}
        for e in reversed(E):
            if e['id'] in faites: faites.update(e['apres'])
        print(s, n, [e['id'] for e in E if e['id'] not in faites and set(e['apres']) <= faites])


if __name__ == '__main__':
    main()
