# Touhou 5: Mystic Square — Mega Drive port

*[Version française plus bas](#touhou-5--mystic-square--portage-mega-drive).*

Unofficial Mega Drive / Genesis port of **Touhou Kaikidan ~ Mystic Square** (東方怪綺談), the fifth Touhou game, made by
**ZUN** for the NEC PC-98 (1998). Hobby project, non-commercial.

The whole game is here: six stages, the Extra stage, four characters, four difficulty levels, all endings, **five languages**
(English, French, Spanish, Brazilian Portuguese, Japanese), and a **music room with the tunes of all five PC-98 Touhou games** (107 in total).

The ROM is available in the repository's [*Releases*](https://github.com/MADevil666/touhou5-md/releases/latest)
and on [itch.io](https://madevil666.itch.io/touhou-5-mystic-square-md). It has been
tested on real hardware (Wondermega RG-M1) and in the BizHawk emulator; a player also reports that v1.3 runs well on a PAL Mega Drive.

**[Illustrated guide](https://claude.ai/artifact/NSEXBY8eoD7KURaitsiczF)**: the game, how to play, languages, how the port works, and what had to be adapted
(also [in French](https://claude.ai/artifact/Ef1RXBn7ytMw3RkL2BjVxC)).

This repository contains **only the port's tools and source code**, plus its French, Spanish and Portuguese translations: no
file, graphics or music from the original game. To build it, you need the original game and to regenerate the data (see below).

## Credits

- Original game, graphics and music: **ZUN** (Amusement Makers, 1998). All rights to the game belong to its author.
- English texts: from the English fan translation patch of the PC-98 game.
- Mega Drive port, French, Spanish and Portuguese texts: MADevil, with the help of an AI assistant (Claude).
- [ReC98](https://github.com/nmlgc/ReC98) (nmlgc), the reconstructed source code of the PC-98 games: the reference for patterns, speeds, hitboxes and scoring.
- [SGDK](https://github.com/Stephane-D/SGDK) (Stephane Dallongeville). `src/drv_xgm2.s` and `gen/pilote/` are a modified version of its XGM2 sound driver.
- PMDWin (C60, based on PMD by M. Kajihara), used to log the music.
- Fonts: k8x12 and Misaki (Num Kadoma, [littlelimit.net](https://littlelimit.net/)).
- SEGA and Mega Drive are trademarks of SEGA.

## How it works

The PC-98 has an x86 processor and the Mega Drive a 68000, so the original program cannot run on the console. The game was rewritten in C and
68000 assembly. Its logic works in the original's own units, and the display is scaled to 7/12 at the last moment. Graphics, stage scripts, music
and texts are converted from the original files by Python scripts.

| Folder | Contents |
|---|---|
| `extraction/` | readers for the original archives and formats (`.DAT`, BFNT, MPN, CDG, stage scripts) |
| `megadrive/gen/` | converters: graphics, endings, texts, music (PMD → XGM2), sound effects |
| `megadrive/gen/lang/` | French, Spanish and Portuguese translations |
| `megadrive/gen/pilote/` | modified XGM2 sound driver |
| `megadrive/src/` | the game (SGDK): `main.c`, bullet engine `bullets.s`, enemies `enemies.s`, player shots `shots.s`, Extra stage, endings, menus |
| `megadrive/test/` | automated tests in BizHawk (every boss, stage, ending, menu and language) |

Detailed technical notes, including every known difference from the original, are in [`megadrive/README.md`](megadrive/README.md) (in French).

## Building

- Windows, Python 3 with `numpy`, `scipy`, `Pillow`; [SGDK 2.11](https://github.com/Stephane-D/SGDK) (path in the `GDK` variable);
  BizHawk for sound effects and tests (path in `BIZHAWK`).
- The game with its English patch in `sourcepc98/`, and the Japanese game in `sourcejp/`.

1. `python extraction/dat.py sourcepc98 extraction/data` and `python extraction/dat.py sourcejp extraction/data/JP`
2. Music logs (`megadrive/gen/journaux/*.npz`): build `journal.cpp` with PMDWin, modified by `pmdwin.patch`, run it on each `.M` file, then run `relever.py`.
3. Sound effects: `python gen/sfx.py`, from `megadrive/`.
4. `build.bat data` converts everything and produces `mdt5.bin`; `build.bat` alone only recompiles.

---

# Touhou 5 : Mystic Square — portage Mega Drive

Portage Mega Drive non officiel de **Touhou Kaikidan ~ Mystic Square** (東方怪綺談), le cinquième Touhou, créé par **ZUN** sur
NEC PC-98 (1998). Projet d'amateur, sans but commercial.

Le jeu est complet : six niveaux, le niveau Extra, quatre personnages, quatre difficultés, toutes les fins, **cinq langues**
(anglais, français, espagnol, portugais du Brésil, japonais), et une **salle de musique avec les morceaux des cinq Touhou du PC-98** (107 en tout).

La ROM est dans les [*Releases*](https://github.com/MADevil666/touhou5-md/releases/latest) du dépôt
et sur [itch.io](https://madevil666.itch.io/touhou-5-mystic-square-md). Elle a été testée sur une vraie
console (Wondermega RG-M1) et dans l'émulateur BizHawk ; selon un joueur, la v1.3 tourne bien aussi sur une Mega Drive PAL.

**[Guide illustré](https://claude.ai/artifact/Ef1RXBn7ytMw3RkL2BjVxC)** : le jeu, comment jouer, les langues, le fonctionnement du portage et ce qu'il a fallu adapter
(aussi [en anglais](https://claude.ai/artifact/NSEXBY8eoD7KURaitsiczF)).

Ce dépôt contient **seulement les outils et le code source du portage**, avec ses traductions française, espagnole et portugaise : aucun
fichier, graphisme ni musique du jeu d'origine. Pour compiler, il faut le jeu d'origine et régénérer les données (voir plus bas).

## Crédits

- Jeu, graphismes et musiques d'origine : **ZUN** (Amusement Makers, 1998). Tous les droits sur le jeu appartiennent à son auteur.
- Textes anglais : ceux du patch de traduction amateur du jeu PC-98.
- Portage Mega Drive, textes français, espagnols et portugais : MADevil, avec l'aide d'un assistant IA (Claude).
- [ReC98](https://github.com/nmlgc/ReC98) (nmlgc), code source reconstitué des jeux PC-98 : la référence pour les motifs, vitesses, zones de contact et scores.
- [SGDK](https://github.com/Stephane-D/SGDK) (Stephane Dallongeville). `src/drv_xgm2.s` et `gen/pilote/` sont une version modifiée de son pilote sonore XGM2.
- PMDWin (C60, d'après PMD de M. Kajihara), pour relever les musiques.
- Polices : k8x12 et Misaki (Num Kadoma, [littlelimit.net](https://littlelimit.net/)).
- SEGA et Mega Drive sont des marques de SEGA.

## Fonctionnement

Le PC-98 a un processeur x86 et la Mega Drive un 68000 : le programme d'origine ne peut pas tourner sur la console. Le jeu a donc été réécrit en C et
en assembleur 68000. Sa logique travaille dans les unités de l'original, et l'affichage est réduit à 7/12 au dernier moment. Graphismes, scripts des
niveaux, musiques et textes sont convertis depuis les fichiers d'origine par des scripts Python.

| Dossier | Contenu |
|---|---|
| `extraction/` | lecture des archives et formats d'origine (`.DAT`, BFNT, MPN, CDG, scripts de niveau) |
| `megadrive/gen/` | convertisseurs : graphismes, fins, textes, musiques (PMD → XGM2), bruitages |
| `megadrive/gen/lang/` | traductions française, espagnole et portugaise |
| `megadrive/gen/pilote/` | pilote sonore XGM2 modifié |
| `megadrive/src/` | le jeu (SGDK) : `main.c`, moteur de boulettes `bullets.s`, ennemis `enemies.s`, tirs du joueur `shots.s`, Extra, fins, menus |
| `megadrive/test/` | essais automatiques dans BizHawk (tous les boss, niveaux, fins, menus et langues) |

Les notes techniques détaillées, avec toutes les différences connues par rapport à l'original, sont dans [`megadrive/README.md`](megadrive/README.md).

## Compiler

- Windows, Python 3 avec `numpy`, `scipy`, `Pillow` ; [SGDK 2.11](https://github.com/Stephane-D/SGDK) (chemin dans la variable `GDK`) ;
  BizHawk pour les bruitages et les essais (chemin dans `BIZHAWK`).
- Le jeu avec son patch anglais dans `sourcepc98/`, et le jeu japonais dans `sourcejp/`.

1. `python extraction/dat.py sourcepc98 extraction/data` et `python extraction/dat.py sourcejp extraction/data/JP`
2. Relevés des musiques (`megadrive/gen/journaux/*.npz`) : compiler `journal.cpp` avec PMDWin modifié par `pmdwin.patch`, le lancer sur chaque fichier `.M`, puis lancer `relever.py`.
3. Bruitages : `python gen/sfx.py`, depuis `megadrive/`.
4. `build.bat data` convertit tout et produit `mdt5.bin` ; `build.bat` seul ne fait que recompiler.
