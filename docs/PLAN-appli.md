# Plan : l'appli de construction (Runaway 1, puis 2 et 3)

## Règles (non négociables)
1. **Rien sur le système.** Aucun installeur, aucun registre, aucun PATH, aucun fichier hors du dossier de l'appli (pas de %TEMP%, %APPDATA%, ~/.ghidra, cache pip). 
2. **Windows frais suffit** : ni Python, ni Java, ni Visual Studio, ni Ghidra supposés présents.
3. **Tout est construit sur le PC de l'utilisateur, à partir de sa copie GOG.** Rien de dérivé du jeu n'est distribué avec l'appli.
4. **Plusieurs jeux** : un fichier de description par jeu (`games/runaway1.json`, puis 2 et 3). L'appli ne change pas.

## Forme
- Un **dossier** à décompresser avec un `.exe` (pas un exe unique : il se décompresserait dans %TEMP% à chaque lancement).
- Python embarqué (version "embeddable") + fenêtre simple. Dossiers : `app/`, `tools/` (téléchargés), `work/` (exports et builds), `out/` (résultat), `logs/`.

## Étapes de réalisation
1. **Socle "local only"** : lanceur de programmes qui redirige USERPROFILE, APPDATA, LOCALAPPDATA, TEMP, HOME et le dossier utilisateur de Ghidra vers le dossier de l'appli ; pas de PATH système. Test avant/après des dossiers système pour prouver qu'on n'y écrit rien.
2. **Téléchargeur d'outils** : Ghidra 12.1.3, JDK 21, Python embeddable (+ pefile, capstone), MSVC portable (compilateur x86 + SDK Windows, sans installateur). Empreintes vérifiées, reprise si coupure, affichage de la taille avant de télécharger, accord de l'utilisateur sur les licences (MSVC).
3. **Compilateur portable** : faire passer `native/build_native.py` et `gen/` avec le MSVC portable (aujourd'hui `vcvars32.bat` et les chemins Windows Kits sont codés en dur). Si impossible : tester llvm-mingw.
4. **Écran "Jeu"** : choisir le dossier GOG, vérifier (Runaway.exe : taille et empreinte, binkw32.dll, dossiers de données), message clair "version supportée / inconnue". Détection automatique dans les dossiers GOG usuels.
5. **Écran "Outils"** : état de chaque outil (présent / à télécharger), bouton de téléchargement.
6. **Écran "Construire"** : étapes de `ghidra_chain.ps1` + `rebuild.py` réécrites sans PowerShell (Python), barre d'étapes, journal en direct, reprise après échec, durée annoncée (~15 min Ghidra + compilation), contrôle final (jeu construit et fichiers présents).
7. **Écran "Résultat"** : version Windows (exe + dll à côté du jeu) ; version Deck (dossier prêt à copier, lanceur, indications pour l'entrée Steam, envoi SSH en option) ; boutons "ouvrir le dossier du jeu / des sauvegardes / des journaux".
8. **Test à blanc final** : Windows frais (Windows Sandbox si disponible, sinon une autre machine) avec uniquement le dossier de l'appli et le dossier GOG ; même `native_all.inc`, jeu lancé jusqu'au titre ; contrôle "rien écrit hors du dossier".
9. **Documentation** : mode d'emploi court (docs/), liste des outils téléchargés et licences.

## Questions ouvertes
- **`private/`** (corrections à la main et tables de scènes issues du code décompilé) : à garder pour usage perso, ou à régénérer pour pouvoir partager l'appli un jour.
- **MSVC portable** : à confirmer avec un test réel (étape 3) avant d'aller plus loin.
- **Runaway 2 et 3** : ensuite, une fois l'appli stable sur le 1 ; chaque jeu apporte ses tables (adresses, corrections) dans son propre dossier.
- **RecompLauncher** (l'outil générique que Longshot utilise) : pas retenu pour l'instant ; à tester seulement si notre appli devient trop lourde à maintenir.

## Ordre conseillé
1 → 2 → 3 (point de risque, à lever en premier) → 4 → 5 → 6 → 7 → 8 → 9.

## État (13 décembre 2026, soir)
Étapes 1 à 3 faites et vérifiées :
- `app/localenv.py` (environnement redirigé), `app/download.py` (reprise + SHA-256), `app/tools.py` (Ghidra 12.1.3, JDK 21, Python 3.11 embarqué avec pefile et capstone),
  `app/msvc.py` + `app/msi.py` (MSVC 14.44 et SDK 10.0.26100 sans installeur : les .msi sont dépaquetés en Python pur, **msiexec est interdit** : il écrit dans C:\Windows\Installer),
  `app/syscheck.py` (avant/après : liste ce qui a été écrit hors du dossier de l'appli).
- Vérifié : Ghidra headless lancé par l'appli n'écrit rien hors du dossier ; `native_game.dll` se construit avec le compilateur portable (même taille que l'original, 151 octets différents, non lancé).
- Reste : écrans (jeu, outils, construire, résultat), chaîne Ghidra en Python, test sur Windows vierge.
- Incident : mes premiers essais avec msiexec ont laissé 11 petits fichiers `SourceHash{...}` (20 Ko) dans C:\Windows\Installer ; suppression impossible sans droits administrateur.

## Test de bout en bout (13 décembre 2026, 19:18)
Clone vierge du dépôt + dossier GOG seulement ; `start.bat` (télécharge Python), puis l'appli : outils, Ghidra (8 étapes, 14 min), génération, compilation, paquet.
- `native_all.inc` identique à l'octet près à celui du jeu actuel ; `native_game.dll` 3 898 368 octets (même taille) ; `runaway_native.exe` 4 608 octets.
- Dossier du jeu GOG inchangé ; aucun nouveau fichier dans C:\Windows\Installer ; `syscheck` : seuls d'autres programmes ont écrit hors du dossier (Discord, Oculus, kDrive, Dell, Adobe, ...).
- Pas encore fait : lancer le jeu construit par l'appli ; test sur un vrai Windows vierge (Windows 10 Famille : pas de Windows Sandbox) ; bouton "Parcourir".
