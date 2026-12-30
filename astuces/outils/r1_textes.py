"""Source des astuces de Runaway 1 : python -I r1_textes.py écrit r1/chapitreN.json et r1/fr/chapitreN.json.
Une étape : (id, apres, fait, titre, indice, piste, [gestes]) ; un geste : texte, ou (texte, fait).
`fait` : numéros d'objets du chapitre, "a|b" (un des deux), "a&b" (les deux), "!a" (sans), None (jamais détectée)."""
import json, os

CH = {}

CH[2] = [
 ('olivaw', [], '8', 'Faire examiner le crucifix', "La restauratrice n'a pas de temps pour vous. Elle restaure ce qui est sur son étagère.", 'Observez sa façon de travailler, empruntez ses outils, puis glissez le crucifix parmi ses pièces.', ["Parlez au professeur Olivaw jusqu'au refus.", 'Derrière le store, prenez le pinceau à talc et le vernis incolore.', "Posez discrètement le crucifix sur l'étagère."]),
 ('bureau', ['olivaw'], '16|17', 'Visiter le bureau de Clive', 'Quelque chose se cache derrière la science.', 'Déplacez les livres posés sur le bureau.', ['Dans le couloir, regardez la machine à café.', 'Entrez chez Clive et prenez les livres sur son bureau.']),
 ('willy', ['bureau'], '13|17', 'Se faire un allié au sous-sol', "L'agent d'entretien connaît les bonnes adresses du musée.", 'Parlez-lui, partez, puis revenez.', ['Descendez parler à Willy et prenez sa carte.', 'Sortez, revenez lui reparler.', ("Examinez la carte depuis l'inventaire.", '13')]),
 ('code', ['willy'], '17', "Entrer au laboratoire d'analyse", "Quelqu'un connaît le code : faites-lui taper à votre place.", 'Un peu de vernis sur le clavier gardera la trace de ses doigts.', ['Vernissez le clavier.', "Appelez Willy au téléphone en vous faisant passer pour l'ami de son client.", "Changez de pièce le temps qu'il reparte.", 'Passez le pinceau à talc, puis tapez 8137 et validez.']),
 ('enregistreur', ['code'], '5', 'Ouvrir la chambre isotherme', "Elle n'obéit qu'à une voix.", 'La clé trouvée au labo entre dans le trou du bureau.', ['Prenez la clé sur la table du labo.', "Ouvrez le coffre chez Clive et prenez l'enregistreur.", 'Enregistrez la voix du professeur Olivaw.']),
 ('masque', ['enregistreur'], '11|12', "Réanimer l'enregistreur", 'Une pile fatiguée reprend vie au grand froid.', "Il faut de quoi la plonger dans l'azote sans vous brûler.", ["Essayez l'enregistreur sur la chambre : il lâche.", 'Prenez la louche au fond du labo et posez-y la pile.', "Plongez-la dans l'azote liquide, puis remontez la pile dans l'enregistreur.", 'Ouvrez la chambre et prenez le masque.']),
 ('rubis', ['masque'], '14|24|25', 'Donner de la puissance au laser', 'Le masque cache quelque chose de précieux.', "Combinez-le avec l'objet maya.", ["Utilisez le masque avec l'étrange objet maya.", ('Récupérez le rubis.', '12'), 'Placez le rubis dans le laser.']),
 ('cafe', ['rubis'], '15|7&16', 'Remplir la machine à café', "Sans café, pas de restauratrice. L'exposition en a, sous une forme ancienne.", "Il faut le moudre, puis l'emballer pour que Willy y croie.", [("Prenez le pot de grains à l'exposition et montrez-le à Willy.", '14|24|25'), 'Moulez les grains avec la fraise du professeur.', 'Récupérez le paquet vide dans la poubelle du couloir et remplissez-le.', 'Donnez le paquet à Willy.', ('Faites un café à la machine.', '15')]),
 ('fin', ['cafe'], None, 'Récupérer le crucifix et le faire parler', 'Portez la tasse à qui la réclame.', "Une fois l'objet restauré, direction le scanner.", ['Donnez le café au professeur Olivaw.', 'Reprenez le crucifix.', "Allez le scanner au laboratoire d'analyse."]),
]

CH[3] = [
 ('cabane', [], '6|9|10|14|15|16|20|22', 'Sortir de la cabane', 'Le soleil et le congélateur peuvent travailler pour vous.', "Ce qui fond s'allège, et ce qu'il y a dessous se découvre.", ['Ramassez soufflet, nettoyant, boule de portemanteau, pied-de-biche et peau de chamois.', 'Mouillez la peau de chamois avec le nettoyant et lavez la petite fenêtre.', 'Ouvrez le couvercle du congélateur, débranchez-le, ouvrez la vidange.', 'Poussez le congélateur, forcez la trappe et ouvrez-la.']),
 ('camp', ['cabane'], '9&16', 'Faire le tour du bus', "Les filles ont beaucoup d'affaires, et quelques soucis.", 'Regardez sous les lits, au fond du bus et sous la grille.', [('Fouillez la malle de Lula.', '15'), ('Prenez rouge à lèvres, lunettes et aspirateur dans le bus.', '20'), 'Au fond, parlez à Carla du réfrigérateur.', ('Aspirez la grille pour récupérer le cachet.', '9'), ("Prenez le fil et l'aiguille près des bottes.", '16')]),
 ('poudre', ['camp'], '29|30|12', 'Fabriquer une munition', 'Le vieux wagon garde de la poudre.', 'Il faut percer le bon baril avec un outil que vous fabriquerez.', ["Au cimetière d'avions, prenez la chaîne vide et le casque.", 'Prenez le seau sous la cabane.', 'Assemblez la vis du seau et la boule : voilà un tournevis.', 'Percez le baril de poudre, seau dessous.', 'Remplissez le rouge à lèvres de poudre.']),
 ('huile', ['poudre'], '12', "Obtenir l'huile solaire", 'Mariola ne prête son huile que quand elle se trouve assez bronzée.', 'Échangez ses lunettes contre des lunettes plus sombres.', ['Trempez vos lunettes dans la flaque du puits de pétrole.', "Au camp, attendez qu'elle pose les siennes et échangez.", "Prenez l'huile solaire."]),
 ('mitrailleuse', ['huile'], '12&!14&!29&!30', 'Plan : bloquer les tueurs', "La mitrailleuse de l'avion est grippée et vide.", 'Il faut la graisser, puis une chaîne pleine.', ['Prenez tous les rouges à lèvres et remplissez-les de poudre.', 'Mettez les balles dans la chaîne vide.', "Graissez la mitrailleuse avec l'huile solaire.", 'Chargez la chaîne.']),
 ('hangar', ['camp'], '19|21|26|4|5', "Plan : trouver de quoi s'envoler", "Le gardien du hangar a soif. Encore faut-il l'occuper.", 'Une ancienne basketteuse saurait le distraire.', ['Regardez par la porte puis la fenêtre de derrière.', 'Recousez le ballon, gonflez-le avec le soufflet.', 'Lancez-le à Lula.', 'Pendant la partie, mettez le cachet dans la bière.']),
 ('explosifs', ['hangar', 'mitrailleuse'], '5', 'Plan : attirer les tueurs dehors', 'Il faut des explosifs. Les fourmis adorent le beurre de cacahuètes.', 'La remise est fermée : faites-la ouvrir par les fourmis. La clé du réfrigérateur est cachée derrière le bus.', ['Prenez le pot de beurre de cacahuètes près de Rocco.', 'Frappez la moto au pied-de-biche et prenez le repose-pied.', "Enfoncez-le dans l'essieu du bus, tournez la manivelle, fouillez la sacoche.", ('Ouvrez le réfrigérateur et prenez le beurre.', '4|5'), 'Mettez beurre et cacahuètes dans le casque.', 'Faites chauffer le casque sur le congélateur.', 'Étalez la pâte sur la remise du wagon.', 'Ramassez dynamite et détonateur.']),
 ('fin', ['explosifs'], None, "Lancer l'évasion", "Il ne manque plus qu'un grand bruit.", "Le puits de pétrole fera l'affaire.", ['Installez les explosifs au puits de pétrole.']),
]

CH[4] = [
 ('douglasville', [], '32|46|28', 'Explorer Douglasville', 'La banque et le bureau du shérif gardent des bricoles utiles.', 'Fouillez chaque bâtiment, y compris par terre.', ['Prenez les bûches chez le shérif.', ("À la banque, prenez le tampon et l'agrafeuse.", '32|46'), 'Au saloon, prenez le pot de fleurs et le sécateur.', "Actionnez la catapulte de l'atelier, prenez le bloc à poncer au balcon.", 'Devant la mine, ramassez la burette.']),
 ('joshua_cle', ['douglasville'], '10|12|45|13|18', 'Aider Joshua', 'La roue de la moto doit entraîner la machine. Ensuite, il lui faut une clé de 10.', "La sangle du chariot, une fois agrafée, fera une courroie. La clé, c'est l'artiste qui l'a.", ["Regardez le chariot près de l'hôtel puis coupez sa sangle.", 'Essayez la sangle sur la moto, puis agrafez-la.', 'Donnez la courroie à Joshua.', 'Demandez la clé à Saturne.', 'Remplissez la burette à sa fontaine, avec sa permission.', 'Jetez le pot de fleurs du balcon, puis ramassez la clé en bas.', 'Portez-la à Joshua.']),
 ('oeuvre', ['joshua_cle'], '12|45|13|18', "Créer une œuvre d'art", 'Saturne ne cède son carburant que contre une œuvre.', 'Une pierre polie, puis illuminée.', ['Prenez la pierre près du puits de Mama Dorita.', 'Poncez-la.', "Ajoutez-lui le morceau d'ambre et montrez-la."]),
 ('essence', ['oeuvre'], '45|13|18', 'Doser le carburant', "Il faut 40 cm3 de concentré dans un litre d'eau, avec deux tubes de 50 et 30.", 'Videz le 50 dans le 30 pour obtenir des différences.', ['Remplissez le 50, versez dans le 30 (reste 20).', 'Videz le 30, versez-y les 20.', 'Remplissez le 50, complétez le 30 : il reste 40 dans le 50.', "Ajoutez-les à la bouteille d'eau."]),
 ('joshua', ['essence'], '13|18|19', 'Faire partir Joshua', 'La machine attend son carburant et un air de musique.', 'Cinq notes, dans le bon ordre.', ["Mettez l'essence dans la moto.", 'Jouez Do, Sol, Mi, Si, La.', ('Prenez le casque au fond du cratère.', '13'), 'Dans la tente, prenez la torche et la corde.']),
 ('cellule', ['joshua'], '9|8|7|17', 'Libérer le docteur', "Le sous-sol de la banque d'abord, puis la vieille locomotive.", 'Une statue lourde et une catapulte ouvrent le plancher ; la clé est coincée dans la cheminée de la locomotive.', ['Racontez à Sushi ce que vous avez vu à la banque.', 'Offrez le casque à Saturne.', 'Au chalumeau et à la grue, posez la statue sur la catapulte.', 'Actionnez le levier.', 'Mettez les bûches dans la chaudière.', "Versez cinq burettes d'eau dans le réservoir.", 'Allumez au chalumeau, tournez la valve, tirez le levier.', ('Ramassez la clé de la cellule.', '9|8')]),
 ('coffre', ['cellule'], '17', 'Trouver la carte de la mine', "Le docteur enfermé avait l'oreille fine.", 'Son stéthoscope fait parler le coffre.', ['Ouvrez la cellule et prenez le liniment.', 'Au sous-sol de la banque, essayez le coffre.', 'Retournez chercher le stéthoscope.', '85 à droite, 29 à gauche, 54 à droite.']),
 ('mine', ['coffre'], None, 'Entrer dans la mine', 'Oscar a la force, et un péché mignon.', 'Fabriquez-lui du tabac à chiquer, puis redemandez.', ['Demandez son aide à Oscar.', 'Tampon et jatte font un mortier.', 'Écrasez les feuilles et mélangez le liniment.', 'Donnez le tabac à Oscar, demandez son aide.', 'Entrez dans la mine.']),
]

CH[5] = [
 ('descente', [], '8|9|11', 'Descendre vers le village', 'Une corde ne tient que bien ancrée.', "Il faut un clou, et de quoi l'arracher.", ['Ramassez planche, tête de pioche et fémur.', 'Faites une pioche et arrachez le grand clou.', 'Essayez la corde sur le rocher, plantez le clou, attachez la corde.']),
 ('crypte', ['descente'], '9', 'Ouvrir la crypte', 'La bouche de la statue est encombrée.', 'Une branche fait un bon cure-bouche.', ['Essayez le crucifix sur le monolithe.', 'Prenez une branche du buisson et nettoyez la bouche.', 'Remettez la clé, entrez.']),
 ('tomahawk', ['crypte'], '11|12|13', "S'équiper d'une lame", 'Une grotte, au fond à droite.', 'Regardez près de la statue.', ['Prenez le tomahawk dans la grotte.']),
 ('corde', ['tomahawk'], '12|13', 'Récupérer de la corde', 'La vôtre est restée accrochée là-haut.', 'On peut remonter par les toits.', ['Entrez dans une maison au fond à gauche.', 'Sur le toit : porte de gauche, puis la plus à droite, puis celle de gauche.', 'Coupez la corde et ramassez le bout.']),
 ('attelle', ['corde'], None, 'Soigner la jambe de Gina', 'Deux planchettes et un lien.', 'Le tomahawk sait aussi couper le bois.', ['Coupez la longue planche.', "Ajoutez la corde et posez l'attelle sur Gina."]),
]

CH[6] = [
 ('dorita', [], '21', 'Interroger Mama Dorita', 'Elle sait parler aux morts, mais il faut y mettre du vôtre.', 'Puis donnez des nouvelles à Gina et à Sushi.', ['Demandez à Mama Dorita, puis parlez à Gina.', 'Allez voir le cratère.', "À l'hôtel, racontez tout à Sushi.", ('Prenez le tisonnier près de la cheminée.', '21')]),
 ('robbie', ['dorita'], '21&!9', 'Trouver de quoi entrer en transe', "Au saloon, un nouveau venu a des recettes. Rien n'est gratuit.", 'Votre hache lui plaira.', ['Donnez le tomahawk à Robbie.', 'Faites goûter le résultat à Mama Dorita.']),
 ('joe', ['robbie'], '15|12|13|16', 'Retrouver la piste de Joe', "Il faut d'abord interroger l'au-delà. Le cuisinier attend ses ingrédients.", 'Après la séance, la piste passe par Douglasville : la caravane de Joe, puis Sushi.', ['Séparez les gousses de la branche.', 'Prenez le scalpel dans la sacoche du docteur.', 'Chauffez-le dans la cheminée et ouvrez les gousses.', 'Donnez les graines à Robbie, puis suivez la séance.', 'Parlez à Sushi, puis à Saturne.', 'Forcez la porte au tisonnier.', ('Regardez dans le vide-poche.', '14'), 'Montrez la brochure à Sushi.', 'Sortez de la ville, revenez.', "Retournez prendre l'habit de nonne."]),
 ('oscar', ['joe'], '13|16', 'Capturer les tueurs', "Il vous faut un costaud avec de l'autorité.", 'La locomotive a encore quelque chose à cracher.', [("Libérez de la vapeur et ramassez l'étoile.", '12|13'), "Donnez l'étoile à Oscar.", 'Félicitez-le, puis prenez le sac chez le shérif.', ('Portez-le à Sushi.', '16')]),
 ('fin', ['oscar'], None, 'Piéger les Sandretti', "Un enregistrement peut faire dire n'importe quoi.", 'Il faut les voix des deux tueurs et celle de Gina.', ['Parlez cinéma avec Sushi pour obtenir le lecteur.', 'Enregistrez les prisonniers.', 'Enregistrez Gina chez Mama Dorita.', "Remettez l'enregistrement à Sushi."]),
]


def cond(c, ch, cles):
    if c is None: return None
    def cle(t):
        n = t.lstrip('!'); k = 'c%d_objet%s' % (ch, n)
        cles[k] = {'type': 'objet', 'chapitre': ch, 'id': int(n)}
        return {'non': k} if t[0] == '!' else k
    ou = [{'tous': [cle(t) for t in a.split('&')]} if '&' in a else cle(a) for a in c.split('|')]
    return {'un': ou} if len(ou) > 1 else ou[0]


def generer(jeu, CH):
    base = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'r%d' % jeu)
    os.makedirs(base + '/fr', exist_ok=True)
    cles = {}
    def ecrire(path, data):
        open(path, 'w', encoding='utf-8', newline='\n').write(json.dumps(data, ensure_ascii=False, indent=2) + '\n')
    for n, steps in CH.items():
        logic, texts = [], {}
        for i, apres, fait, titre, indice, piste, gestes in steps:
            g = [x if isinstance(x, tuple) else (x, None) for x in gestes]
            logic.append({'id': i, 'apres': apres, 'fait': cond(fait, n, cles),
                          'reponse': [dict({'id': str(k)}, **({'fait': cond(f, n, cles)} if f else {})) for k, (_, f) in enumerate(g, 1)]})
            texts[i] = {'titre': titre, 'indice': indice, 'piste': piste, 'reponse': {str(k): t for k, (t, _) in enumerate(g, 1)}}
        ecrire('%s/chapitre%d.json' % (base, n), {'jeu': 'runaway%d' % jeu, 'chapitre': n, 'etapes': logic})
        ecrire('%s/fr/chapitre%d.json' % (base, n), texts)
        print('chapitre', n, len(steps), 'étapes')
    ecrire(base + '/cles.json', dict(sorted(cles.items())))


if __name__ == '__main__':
    generer(1, CH)
