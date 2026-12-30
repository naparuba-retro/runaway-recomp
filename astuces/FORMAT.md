# Système d'astuces : format des définitions

Aucune astuce n'est écrite dans le code. Un jeu = un dossier :

    r3/cles.json             comment savoir qu'une clé est vraie (sans aucun texte)
    r3/chapitre6.json        les étapes : identifiants et conditions (sans aucun texte)
    r3/fr/chapitre6.json     les textes français du carnet
    r3/fr/objets.json        le nom de chaque objet tel que le jeu français l'affiche

## Clés (`cles.json`)

| `type` | Vrai quand | Champs |
|---|---|---|
| `objet` | l'objet est dans l'inventaire | `id` + `chapitre` (numéro du jeu, identique dans toutes les langues : jeu 1), sinon nom lu dans `<langue>/objets.json` (jeu 3) |
| `lieu` | le joueur est dans ce lieu | `id` |
| `drapeau` | un octet de l'état du jeu vaut une valeur | `adresse`, `valeur` ou `au_moins`, `chapitre` |
| `a_trouver` | jamais (détection pas encore identifiée) | `quoi` : ce qu'il faut observer |

## Conditions

    "nom_de_cle"                    la clé est vraie
    {"tous": [c1, c2]}              toutes vraies
    {"un":   [c1, c2]}              au moins une vraie
    {"non": c}                      fausse

## Étapes (`chapitreN.json`)

| Champ | Rôle |
|---|---|
| `id` | nom unique |
| `apres` | étapes à finir avant celle-ci |
| `fait` | condition : l'étape est accomplie (`null` : jamais détectée, pour la dernière) |
| `reponse` | liste de gestes : `id`, et un `fait` facultatif |

## Textes (`<langue>/chapitreN.json`)

Rangés par identifiant d'étape : `titre` (objectif, sans rien révéler), `indice` (palier 1),
`piste` (palier 2), `reponse` (palier 3 : un texte par identifiant de geste).

## Ajouter une langue

Copier `fr/` en `en/`, `de/`… et traduire les valeurs, jamais les identifiants. Rien d'autre à toucher.

- Un texte absent est affiché en français.
- `objets.json` suit la langue **du jeu**, pas celle du carnet : recopier les noms tels que le jeu les
  affiche, sinon la détection ne marche pas.

## Règles (les seules que le programme applique)

1. Une étape est **faite** si sa condition `fait` est vraie, **ou** si une étape qui vient après elle est faite.
2. Elle est **ouverte** si elle n'est pas faite et que toutes ses étapes `apres` le sont.
3. Le carnet n'affiche que les étapes ouvertes, dans l'ordre du fichier.
4. Au palier 3, un geste dont le `fait` est vrai est barré.

La règle 1 règle le cas des objets consommés (le crochet disparaît, mais ce qu'il a permis prouve qu'on l'a eu).
Rien n'est mémorisé à part : tout se relit dans l'état du jeu, donc charger une ancienne sauvegarde reste juste.

## Drapeaux : précautions

Un drapeau n'a de sens que dans son chapitre : le jeu réutilise la zone. Dans la partie de Gina
(Runaway 3, chapitre 6), l'octet de `serveur_daccord` vaut 1 sans raison : l'étape l'exige donc avec
`laverie_ouverte`. Vérifier tout nouveau drapeau sur des sauvegardes d'avant et d'après.

## Si une détection manque

L'étape reste ouverte jusqu'à ce qu'une étape suivante soit détectée (règle 1). Au pire, le carnet montre
une étape de trop : il ne dévoile jamais la suite.

## Jeu 1 : état

Chapitres 2 à 6 écrits (`outils/r1_textes.py` les régénère, `outils/test_r1.py` les évalue sur les sauvegardes,
`outils/save_r1.py` lit une sauvegarde sans lancer le jeu). Tout repose sur l'inventaire : là où aucun objet ne
sépare deux étapes, elles sont fusionnées. Chapitre 1 non écrit (pas de soluce).

## Jeu 2 : état

Chapitres 1 à 6 écrits (`outils/r2_textes.py` ; `outils/test_r1.py 2` ; `outils/save_r2.py`). Mêmes clés que le
jeu 1 : numéros d'objets. Testé sur les sauvegardes de la partie complète.

## Jeu 3 : état

Chapitres 1 à 6 écrits. Les clés sont des noms d'objets (`fr/objets.json`) : seuls les noms relevés en jeu
servent à la détection, donc les étapes sont plus larges que dans les jeux 1 et 2 (`outils/r3_textes.py`,
chapitres 1 à 5). Les noms sont comparés en français.

## Affichage dans les jeux

Module commun `carnet/` ; branchements `native/carnet_r1.inc`, `native/carnet_r2.inc`, `r3/lift/carnet_r3.h` +
`carnet_state.h`. Les textes voyagent avec le jeu, dans `astuces/rN` à côté de l'exécutable (le constructeur les
copie). Bouton à l'écran et touche H ; à la manette Y ouvre, A avance, B recule.

| | chapitre | objets en poche | testé en jeu (caché) |
|---|---|---|---|
| jeu 1 | 0x5c32cc | 0x9dcd6a (nombre), 0x809c41 | oui |
| jeu 2 | 0x60945c | 0x154af72 (nombre), 0x12b3141 | oui, chapitre 3 |
| jeu 3 | déduit du lieu chargé | 0xc29a49 (liste), noms en 0xc85e10 | oui, chapitre 2 |

Limites connues. Jeu 3 : au tout début du chapitre 4 le carnet peut afficher le 2 ; le chapitre 5 et le début
du 6 (mêmes lieux) sont départagés par les objets ; le bouton reste affiché dans les menus une fois une partie
chargée. Rien n'est essayé en vrai plein écran, sur Steam Deck ni à la manette.
