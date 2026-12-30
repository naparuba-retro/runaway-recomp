# Runaway au doigt : design tactile (Steam Deck)

État au 11 décembre 2026 : **design seulement, rien n'est codé.**
Référence : *Return to Monkey Island* sur iOS. Maquette : `build/maquette/` (hors git, 1280×800, images à titre d'exemple).

## 1. Principes

- On touche directement les choses. Aucun verbe à choisir à l'avance.
- Le doigt cache ce qu'il touche : les informations s'affichent à côté, reliées à la cible par un trait.
- L'écran reste vide : seulement le sac, l'œil et les options.
- Toujours pouvoir renoncer : lâcher ailleurs annule.

## 2. Ce que le jeu d'origine permet

- Chaque objet a **deux actions au maximum**, entre lesquelles le clic droit alterne : regarder / utiliser, regarder / parler,
  utiliser / parler, regarder / sortir, utiliser / sortir (table `DAT_00a69100`, `DAT_007a3da0` pour l'inventaire).
  Il y a donc au plus deux étiquettes.
- L'action par défaut d'un objet est le curseur que le jeu montre au survol (`DAT_009d3d80`).
- Chaque action a déjà sa phrase (« ENTRER PARLER A GINA ») : les étiquettes reprennent ces textes.

## 3. Dans le décor (écrans 1 à 4)

| Geste | Effet |
|---|---|
| Toucher bref sur le sol | Brian y va |
| Toucher bref sur un objet ou une sortie | **Action par défaut** |
| Maintenir sur un objet (environ 0,2 s) | Les deux étiquettes apparaissent, avec leurs traits |
| Glisser sur une étiquette puis lâcher | Cette action ; l'étiquette s'allume au passage |
| Lâcher ailleurs | Rien |
| Promener le doigt | Les objets s'annoncent au passage |
| Toucher pendant une réplique | Passer la réplique |

Règles :
- Les étiquettes restent accrochées à leur objet tant que le doigt ne s'en éloigne pas franchement (sinon on ne
  pourrait pas à la fois explorer et aller les choisir).
- Un objet avec une seule action n'a qu'une étiquette.
- Un petit objet s'accroche à quelques millimètres près, pas seulement au pixel exact.
- Près d'un bord, les étiquettes basculent pour rester à l'écran.

## 4. Boutons

- **Sac** en bas à gauche.
- **Options** en haut à droite.
- **Œil** à gauche des options : un point sur chaque objet actif et une flèche sur les sorties. Il s'éteint au toucher suivant.
- Aucun de ces boutons pendant les vidéos, les gros plans et les énigmes (sauf les options là où le jeu les permet).

## 5. Inventaire (écrans 5 et 6)

- Dans le sac, même geste que dans le décor : maintenir sur un objet montre « Regarder » et « Prendre ».
  Les étiquettes du sac ont une place fixe, à droite, sur le portrait de Brian.
- **Faire glisser** un objet : sur un autre objet du sac pour les combiner ; hors de la grille, le sac se ferme et
  on le porte dans le décor.
- L'objet porté est une petite pastille à côté du doigt (du côté qui a le plus de place) ; la phrase
  « Utiliser X avec Y » s'affiche au-dessus de la cible.
- Lâcher dans le vide range l'objet.

## 6. Dialogues (écrans 7 et 8)

- Au repos : l'image **entière**, un peu réduite (668 px de haut), et les répliques en petit en dessous.
- Dès que le doigt se pose sur les répliques : elles grandissent et montent par-dessus l'image, très vite.
- Un toucher bref agrandit seulement, **il ne choisit pas** (les petites lignes sont trop fines).
- Choisir : toucher la ligne agrandie, ou d'un seul geste poser, glisser, lâcher.
- Après le choix, ou en touchant dehors : retour au petit format. La réduction de l'image est aussi rapide que
  l'agrandissement des lignes.
- Certains menus ont au moins cinq répliques : prévoir six lignes.

## 7. Écrans spéciaux

Dans ces écrans : pas d'étiquettes, pas de sac, pas d'œil. On touche directement.

| Écran | Geste |
|---|---|
| Coffre-fort (chapitre 4) | Un toucher = un cran ; maintenir = répétition, environ 4 crans par seconde, pour entendre le déclic |
| Digicode du laboratoire (chapitre 2) | Toucher les touches ; zone tactile élargie jusqu'à la touche voisine (environ 14 × 9 mm) |
| Clavier musical (chapitre 4) | Toucher les touches |
| Carte de voyage | Toucher un lieu ; l'œil montre les lieux |
| Documents et gros plans | Toucher pour refermer |
| Vidéos et cinématiques | Un toucher montre « Passer », un second passe |
| Charger / sauvegarder | Toucher une vignette ; glisser pour faire défiler |
| Options | Toute la ligne est touchable ; volume et luminosité en glissant |
| Titre, choix du chapitre | Toucher |

### Sortir des énigmes

Ce que fait le jeu d'origine (lu dans le code, pas encore essayé en jouant) :

| Énigme | Sortie d'origine | Code |
|---|---|---|
| Digicode (salles 4140-4142) | Clic sur tout ce qui n'est pas une touche | `FUN_0047ae30` : zone 0 |
| Coffre (salles 6390-6391) | Clic sur tout ce qui n'est pas une commande | `FUN_00519180` : zone 0 |
| Clavier musical | Une zone précise de l'écran (code 0x1b), ou Échap | `FUN_00502ea0` |

Au doigt, « cliquer à côté » est un piège : un toucher un peu à côté d'une touche ferait sortir.

Plan (validé) :
- Un bouton **Retour** visible, en bas à gauche (la place du sac, absent ici), le même sur les trois écrans.
  Bouton B du Steam Deck : même effet.
- Toucher ailleurs ne fait **rien**.
- Les zones des touches et des commandes sont élargies jusqu'à la voisine.
- Sous le capot, sans toucher à la logique du jeu : Retour envoie au digicode et au coffre un clic dans la bande
  noire du haut (zone 0), et Échap au clavier musical.

## 8. Mise à l'écran (Steam Deck, 1280×800, environ 8,5 px par mm)

- Décor : l'image du jeu (1024×600) agrandie à 1280×750, sans les bandes noires du haut et du bas. La phrase
  du bas disparaît, les étiquettes la remplacent.
- Écrans pleins d'origine (sac, options, sauvegardes) en 1024×768 : 1067×800, bandes sur les côtés.
- Zones tactiles : 8 mm au minimum (environ 70 px).

## 9. Le toucher sous Proton (plan validé)

Ce qu'on sait :
- La documentation de Valve dit que l'écran du Deck arrive au jeu comme une souris
  (<https://partner.steamgames.com/doc/steamdeck/faq>).
- Des rapports de la communauté (non vérifiés) disent que Steam peut choisir un autre mode tactile par jeu
  (survol seul, ou rien), auquel cas les touchers n'arrivent pas.
- Le jeu lit la souris par les messages Windows : déplacement `0x200`, appui `0x201`, relâchement `0x202`,
  double clic `0x203`, clic droit `0x204`/`0x205`.

Essai sur le Deck (11 décembre 2026, Proton / Wine 11, 1280×800) : **le toucher arrive comme prévu**. Appui,
maintien de 2,5 s sans clic droit parasite, glissement continu (un déplacement toutes les 6 ms environ),
relâchement au bon endroit. Un double toucher rapide (134 ms) tombant à 15 px n'est **pas** vu comme double clic
par Windows : la couche tactile devra le reconnaître elle-même.

Plan :
- Une **couche tactile** dans la fenêtre du portage, entre Windows et le jeu. Elle reçoit ces messages souris
  (pas d'API tactile : un seul doigt suffit à tout le design) et se teste sur PC à la souris.
- Elle retient l'appui, attend de voir (toucher bref, maintien, glissement), puis envoie au jeu : déplacement,
  **une image d'attente** (le jeu doit d'abord voir ce qu'il y a sous le pointeur), appui, relâchement.
- Le survol sans bouton et le clic droit passent tels quels : souris et pavé tactile continuent de marcher.
- **Premier essai sur le Deck, avant le reste :** un petit programme qui note les messages reçus pendant qu'on
  touche, maintient et glisse. Vérifier en même temps que le portage démarre sous Proton, jamais essayé.
- Si les touchers n'arrivent pas : régler le mode tactile « clic gauche » dans Steam ; en dernier recours,
  lire l'API tactile de Windows.

## 10. Le double toucher sur les sorties (plan validé)

Le double clic existe : sur une sortie qui le permet (table `DAT_009dcea0`), Brian ne marche pas jusque-là,
la sortie est immédiate (message `0x203`, drapeau `DAT_009d4499`). Ailleurs, c'est un clic ordinaire.

Plan :
- Toucher une sortie : Brian y va, **sans aucun délai d'attente**.
- Second toucher sur la même sortie dans les 0,4 s : la couche envoie le double clic, sortie immédiate.
- « La même sortie » suffit, pas le même point : le doigt est moins précis que la souris.

## 11. À vérifier pendant le codage

- Essayer les trois sorties d'énigme en jeu, et voir la zone de sortie du clavier musical (jamais capturée).
- Les petites énigmes que ni les solutions ni les scripts de chapitre ne signalent.
- Les durées (maintien, répétition, transitions) se règlent sur la machine.

## 12. Ordre de réalisation proposé

0. Essai du toucher et du portage sur le Deck.
1. Toucher = souris absolue, image sans bandes : le jeu est jouable au doigt tel quel.
2. Maintien et étiquettes dans le décor.
3. Sac : bouton, glisser-déposer.
4. Œil et options.
5. Dialogues.
6. Écrans spéciaux.

État au 12 décembre 2026 (commits dans le dépôt) : étapes 0 à 5 faites et essayées sur PC ; étape 6 faite en partie.
- Fait : bouton Retour des trois énigmes (codé, jamais vu à l'écran), bouton Passer des vidéos (codé, jamais vu).
- Sans code, comme la souris : titre, choix du chapitre, carte, documents, options, sauvegardes (balayage fait).
- Pas fait : répétition en maintenant sur le coffre, touches élargies des énigmes (les touchers y restent des clics
  ordinaires), image sans bandes noires sur la Deck, B = Retour, déploiement sur la Deck.

État au 13 décembre 2026 (soir) : image agrandie sur la Deck, essayée et jugée fonctionnelle par l'utilisateur (mode Jeu, entrée Steam
« essai_portage.exe » qui lance runaway_native.exe).
- Sous Wine/Proton, la couche tactile et la mise à l'échelle s'allument toutes seules (taille de l'écran = GetSystemMetrics, 1280×800 sur la Deck).
  Variables de réglage : RUNAWAY_TOUCH (0 coupe), RUNAWAY_SCREEN=WxH (0 coupe), RUNAWAY_LOG=fichier (messages du jeu dans un fichier).
- Test sans voir l'écran : un fichier `dump.now` dans le dossier du jeu fait écrire l'image réelle de l'écran dans `screen.raw` (largeur, hauteur, bits, lignes).
- Le haut (84 lignes) n'est coupé qu'en scène ; le bas est gardé (sous-titres). Bouton Options à nous quand le haut est coupé. Bouton B = Retour des énigmes.
- Pas encore vu : la coupe du haut en scène sur la Deck, B, le bouton Retour, le bouton Options.
- Le toucher ne passe pas en mode Bureau de la Deck (essais lancés par SSH) : tester en mode Jeu.
