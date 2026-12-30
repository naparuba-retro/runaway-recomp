# Carnet d'astuces : conception de l'écran

Validée le 2026-12-29 sur maquettes (`build/maquette_astuces/`, `dessine.py` les régénère). Rien n'est codé.
Contenu et règles d'avancement : `astuces/FORMAT.md`. Gestes tactiles : `design-tactile.md`.

## Bouton
- Carnet en haut à droite, à côté de l'œil, dans le style des icônes de chaque jeu. Ni pastille ni clignotement.
- Caché en vidéo, en dialogue, dans les menus et pour un chapitre sans astuces ; visible sur les énigmes.

## Carnet
- Page sur la moitié droite, image du jeu assombrie à gauche, jeu en pause.
- Plusieurs objectifs ouverts : liste « Où j'en suis ». Un seul : affiché directement, sans retour.
- Niveau 1 indice, niveau 2 piste (l'indice reste, en pâle), niveau 3 solution après un appui d'une seconde.
- Solution un geste à la fois (« Geste suivant »), les précédents cochés et barrés.
- Fermeture : croix, ou toucher à gauche. Rouvert, le carnet revient au niveau atteint (jusqu'à la sortie du jeu).
- Objectif accompli : il disparaît, le suivant démarre au niveau 1.

## Commandes
Toucher ou clic ; touche H ; sur la Deck Y ouvre, A avance, B ferme.

## Présentation
Texte d'environ 30 px et boutons d'au moins 64 px en 1280×800. Langue du jeu, français à défaut.

## État

Codé (module `carnet/`). Détails, adresses et limites : `astuces/FORMAT.md`, « Affichage dans les jeux ».
