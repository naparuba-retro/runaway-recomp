# Runaway 2: The Dream of the Turtle: premier état des lieux (13 décembre 2026)

Dossier analysé : `C:\Games\Runaway 2 - The Dream of the Turtle` (GOG 1207659057), `Runaway2.exe` 2 519 040 octets, SHA-256 débutant par 92ecdfa38d414148.

## Même famille de moteur que Runaway 1
- Même chaîne de compilation : MSVC 6 (éditeur de liens 6.0), x86 32 bits, base 0x400000, pas empaqueté (entropie normale), construit le 17/04/2007 (R1 : 19/02/2004).
- Mêmes noms de fichiers : `DATAV\DATAVC00.000` (index des vidéos), `DATAV\DATAVA01.001`, `Resource\RESOURCE.<tag>`, `SAVEGAME.000`, « Chapitre 1 » à « Chapitre 6 ».
- Même mécanisme d'affichage : DirectDraw (ici `DirectDrawCreateEx`, DirectDraw 7), vidéos Bink (`binkw32.dll`), minuteries `timeSetEvent`.

## Différences
| | Runaway 1 | Runaway 2 |
|---|---|---|
| Son | DirectSound (`dsound.dll`) | **Miles Sound System** : `mss32.dll` (48 fonctions `AIL_*`, flux, 3D, réverbération), `mss/mssmp3.asi` et filtres ; Bink branché sur Miles (`BinkOpenMiles`) |
| Données | `Dataa/DATAACA0..6.000` (7 fichiers) | `Dataa/Dataaa.000` : un seul fichier de 364 Mo, autre disposition |
| `RESOURCE.000` | petit | 334 Mo, disposition autre que l'ancien tableau de 100 entiers |
| Taille du jeu | environ 2,4 Go | environ 6 Go |
| Programme | 2568 fonctions, 2015 cibles d'étiquettes, 165 usages de flottants x87 | **3356 fonctions, 2218 cibles d'étiquettes, 303 usages de flottants x87** |
| Code partagé | | seulement 10 % des fonctions de plus de 400 caractères sont identiques à celles de R1 après normalisation : le moteur a beaucoup évolué, ce n'est pas un simple recyclage |

## Ce que ça change pour la recompilation
- La méthode est la même (Ghidra, texte C, compilation avec correctifs). Les formats de données n'ont pas à être décodés : le code recompilé lit les fichiers lui-même.
- Le son passe par une vraie DLL x86 (`mss32.dll` fournie par GOG) : même principe que Bink dans R1, il faut seulement lire les nombres d'arguments dans les noms exportés et fabriquer les appels (`build_native.py` fait déjà cela pour `binkw32.dll`). Sous Proton, Miles est à tester.
- Ce qui est propre à R1 et à refaire pour R2 : la liste des cibles d'étiquettes (`seed/lab_addrs.txt`), les corrections à la main des fonctions (130 pour R1), les corrections de types de globales (861 lignes), `extra.h`, les tables de scènes et de gestionnaires (`private/`), les types des fonctions à flottants.
- Pas encore vérifié : comment la liste des cibles d'étiquettes de R1 avait été produite (script introuvable), et la couche tactile (elle s'accroche à des adresses de R1).

## Fait
- Import et décompilation Ghidra de `Runaway2.exe` : 3 min 12 s, 8,2 Mo de texte, 3356 fonctions (sortie dans `work/runaway2/out/decomp.c` du clone de test, hors git).
