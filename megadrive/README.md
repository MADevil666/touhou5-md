# MDT5 - adaptation Megadrive de Touhou 5, niveaux 1 à 6, Extra et fins du jeu

Moteur de boulettes issu de `Touhou5/abysse-lumen` (original non modifié). Graphismes, script de niveau et dialogues anglais convertis depuis les archives de `sourcepc98`.

- Compiler : `build.bat` -> `mdt5.bin` (`build.bat data` régénère graphismes et musique). SGDK 2.11 cherché dans `%USERPROFILE%\Touhou5\tools\sgdk`, ou variable `GDK`.
- Tester : `bash test/run.sh` ou par ex. `bash test/run.sh sara:2` (BizHawk ; modes `niveau mid sara reel bombe`, suffixe 2 à 6 pour ce niveau : `sara2` = Louise, `sara3` = Alice, `sara4` = Mai et Yuki : persos 0-1 finissent contre Yuki, 2-3 contre Mai ; `sara5` = Yumeko, `sara6` = Shinki, `ouverture2` ; `fin`, `mal` et `generique` = bonnes fins, mauvaises fins et générique seuls ; `continue`, `refus` = menu de continue ; suffixe 7 = Extra : `niveau7:0`, `mid7:0`, `fin7:0`, `sara7:0:2` (le dernier nombre est la première phase d'Alice observée, trois par essai : 2, 6, 10, 14), `galerie7:0` ; `bash test/lot.sh "modes…" "modes…"` lance plusieurs lots à la fois ; perso 0-3 ; résultats dans `test/res`). `python test/planche.py` assemble les captures. `VAGUES=900 bash test/run.sh sara6:0` joue 900 images de vagues avant le boss ; `MORT=1` y ajoute une mort suivie d'un continue. Après `fin:0` à `fin:3` et `mal:0` à `mal:3`, `python test/images.py` compare les captures aux images d'origine (les fonds 3 et 22, remplacés pendant un écran blanc, sont normalement différents).
- Invincible : au menu principal, haut haut bas bas gauche droite gauche droite (la même suite l'enlève ; perdu à l'extinction). Les scores et l'ouverture de l'Extra comptent quand même.
- Lasers fixes (Sara, duo, Mai, Shinki, Alice Extra) : `beam()` répète un tronçon de 24 pixels à l'angle exact ; trait fin et pleine largeur sont précalculés (`beam_tiles`, 26 Ko), les autres dessinés dans `ePix`.
- Touches : B tir, A lent, C bombe, Start pause (`BTN_*` dans `src/main.c`). Dialogues : B ou Start pour avancer, A maintenu pour accélérer. Menus : B ou Start valide, A ou C revient. Après le bonus, le niveau suivant arrive tout seul (416 images, comme TH05) ou dès un appui sur le tir. Dans `test/run.lua`, `A` et `B` gardent leur ancien sens (A = tir), l'échange est fait dans `step`. Menu de l'original sans « Quit » : Start, Extra Start, HiScore, Music Room, Option. Le niveau de départ se choisit dans Option, ligne « Start » (ajout pour les essais).

## Fichiers
- `../extraction/dat.py` : ouvre les archives `.DAT` ; `gfx98.py` : BFNT / MPN / CDG ; `std.py` : scripts de niveau.
- `../extraction/ref/` : ReC98 et PMDWin, références externes, non nécessaires à la compilation.
- `gen/th05.py` : convertit tout vers `src/gfx_data.*` ; un appel à `stage()` par niveau, rassemblés dans la table `stages[]`.
- `gen/title.py` : logo ZUN Soft, titre, menu, sélection, salle de musique -> `src/title_data.*` ; `src/title.h` : ces écrans ; `gen/nuances.py` : passage des images 16 couleurs tramées à 3 palettes en dégradé ; `gen/shots.py`, `gen/hi.py` : tirs des joueurs, records.
- `gen/pmd.py` : interprète du format musical PMD (`.M2`) ; `gen/music.py` : musiques -> VGM/XGM2 et batterie ; `gen/drums.json` : enveloppes de percussions mesurées ; `gen/mesures/` : outils de mesure (ils ont besoin d'un rendu PC-98 de référence, non fourni) ; `gen/sfx.py` : bruitages (à lancer à part, utilise BizHawk) ; `gen/*_proto.py` : anciens générateurs du prototype, inutilisés.
- Intro SEGA retirée pour gagner de la place : `gen/retire/` garde le générateur, les données et le son.
- `gen/end.py` : images, textes de fin et générique -> `src/end_data.*` ; `src/ending.h` : scènes de fin, générique et bilan (inclus par `main.c`).
- `src/extra.h` : niveau Extra (mini-boss, Alice, hexagrammes, flammes, lasers), inclus par `main.c`.
- `src/main.c` : jeu ; `src/bullets.s` : moteur de boulettes.

## Fidèle à l'original
Les 204 vagues (344 ennemis) et leurs scripts, le mini-boss (image 2500), les phases, points de vie et motifs de Sara, le rythme du défilement, les groupes de tir et leur ralentissement, la jauge de rêve, l'alternance des objets, les dialogues.
La logique tourne en unités PC-98 ; l'affichage est à l'échelle 7/12.

Niveau 2 : 283 vagues (383 ennemis), ouverture de la porte puis éclair blanc (images 256-330), mini-boss (image 2750), phases, points de vie et motifs de Louise. Score, vies, bombes, puissance et rêve passent d'un niveau à l'autre.

Niveau 3 : 229 vagues (268 ennemis), mini-boss qui se téléporte (image 5750, laisse une vie), Alice (9600 points de vie, 15 phases), ses deux poupées (500 points de vie, comportements tirés au sort, reviennent ; chaque perte coûte 300 à Alice) et le bouclier tendu entre elles, qui arrête les tirs. Sa musique démarre au milieu du dialogue, comme dans l'original.

Niveau 4 : 352 vagues (535 ennemis), mini-boss qui se dédouble (image 3900, laisse une bombe), puis Mai et Yuki ensemble (4500 points de vie chacune, changements de motifs à 5500 et 2250 au total). Celle qui reste après la chute de sa sœur parle, prend sa propre musique et se bat seule : Yuki (7900, boules de feu indestructibles) ou Mai (7800, boules de neige qui éclatent, lasers tournants). Après le délai maximal du duo, c'est Yuki qui reste. Dialogues : `dialogs[]` contient 3 séries de 8 (duo, Yuki seule, Mai seule), voir `dlgBase`.

Niveau 5 : 229 vagues (437 ennemis), mini-boss (image 4800, 1550 points de vie, laisse une vie), départ de Shinki puis Yumeko (8300 points de vie, 11 étapes) : épées qui tournoient avant de filer, files de tirs, lasers projetés, anneaux à deux virages. Elle est intouchable pendant ses glissades, comme dans l'original.

Niveau 6 : 84 vagues d'un ennemi (sprites et tuiles du niveau 5, comme dans l'original), pas de mini-boss, puis Shinki (22800 points de vie, étapes 2 à 12) : anneaux et gerbes, ouverture des ailes entre six rayons, pluie de boules, murs de tirs et traînées à tête chercheuse, ailes violettes, quatre colonnes de tirs puis de lasers, double spirale devant la ville en feu. Fond qui vire au bleu puis au rouge, particules et lignes tournantes. Les bombes ne retirent presque rien pendant les phases 9 et 10, comme dans l'original. Pas de dialogue après le combat : l'original passe directement à la fin du jeu.
Les ailes (192x72) sont dessinées par le plan B (`bgPlan`), sans aucun sprite : Shinki ne bouge alors que verticalement.

Continues : 3 par partie, comme dans TH05. Reprise sur place, 3 vies, 3 bombes, score à zéro (le dernier chiffre compte les continues), puissance au minimum mais 5 objets « F » (pleine puissance) à ramasser. Un seul continue suffit pour obtenir la mauvaise fin. Code : `gameOver()` dans `main.c`.

Fin du jeu : après Shinki, la bonne fin du personnage (`_ED10` à `_ED13`) ou la mauvaise (`_ED00` à `_ED03`), textes du patch anglais, images d'origine à l'échelle 1:1, trame remplacée par des dégradés (environ 43 couleurs ; la galerie Extra garde ses 16 couleurs et son grain), fondus par masques d'origine, musiques `ED00` (mauvaises fins), `ED01`, `ED02`. Puis le générique calé sur les mesures de `STAFF` (espace, orbe, textes) et le bilan « Skill Verdict » : mêmes statistiques, même formule, mêmes titres (`_UDE`). B ou Start avance, A maintenu accélère ; Start pendant le générique va droit au bilan.

Extra : 3 vies, 3 bombes, puissance et rêve au minimum, pas de continue. 291 vagues, mini-boss (image 5800, 3000 points de vie, 8 déplacements en boucle, laisse une vie), puis Alice et son grimoire (26500 points de vie, 13 motifs, 17 étapes) : pesanteur, lasers qui se referment, flammes par les côtés, anneaux à rebond, lasers en essuie-glace, double gerbe croisée, puis motif final qui accélère quand elle faiblit. Elle est intouchable pendant les bombes. Fond d'hexagrammes animé par rotation de palette, couleurs de chaque phase. Ensuite les 4 fins Extra (`_ED20` à `_ED23`), la galerie des personnages (7 images par personnage, 47 lignes, calée sur la musique `EXED`) et le bilan au rang EXTRA avec son barème.

Règles de score et de jauge comparées à ReC98 (2026-12-24) : le compteur de puissance en trop (`overflow`) passe d'un niveau à l'autre et ne retombe qu'à la perte d'une vie ; la jauge de rêve se vide deux fois plus vite hors du combat contre le boss, à la mort comme pendant une bombe (`BOSSFIGHT`) ; les objets restent à l'arrivée du boss ; un continue n'efface pas les boulettes ; les tirs faits pendant un effacement valent 100 points par boulette (`shotCleared`, sans les tirs à virage ni les anneaux posés hors de `shoot`) ; le tirage des objets repart au hasard à chaque niveau (`dropN`). Essai : `bash test/run.sh regles:0 regles2:3`.

## Différent ou simplifié
- Démos du titre (`playDemo`, `demoStep` dans `main.c`) : après 11 s sans toucher au menu, les quatre démos de TH05 tournent (Reimu niveau 4, Marisa 2, Mima 3, Yuuka 5 ; Lunatic, pleine puissance, musique du titre conservée) ; un bouton les coupe. Touches enregistrées par ZUN (`DEMO0-3.REC`, converties par `gen/demos.py`), corrigées là où le joueur serait touché, car le hasard et les boulettes ne sont pas ceux du PC-98 (`gen/demos.txt`, 11 à 20 % des images). **Tout changement des règles, des tirs ou des niveaux 2 à 5 peut les dérégler** : vérifier avec `bash test/demo.sh 0:- 1:- 2:- 3:-` (0 mort attendue), sinon supprimer `gen/demos.txt`, relancer `bash test/demofix.sh` et recompiler. La démo cachée de l'Extra (gauche + droite) n'y est pas.
- Option Turbo / Slow Mode, comme TH05 (`optSlow`, `slowOn`) : dès 28 boulettes (+ 5 par rang ; 42 + 8 dans TH05, ramené aux deux tiers comme nos salves allégées : avec le seuil d'origine il ne se déclenchait presque jamais), une image sur deux dure un balayage de plus. Le score n'est pas classé, le bilan perd 20 points de concentration, 20 de niveau et 10 de plafond ; l'Extra s'ouvre quand même et n'est jamais ralenti. Essais : `lent`, et `LENT=1` devant les autres modes.
- Extra : ouvert personnage par personnage, après avoir fini le jeu sans continue depuis le niveau 1, à n'importe quel rang (`exOpen` dans `title.h`). Vagues : salves réduites, puis suspendues, selon le nombre de boulettes et d'ennemis vivants (`eShoot`). Mini-boss : anneaux de 9 à chaque image au lieu de 18, en quinconce ; 9 boulettes au hasard au lieu de 12.
- Alice Extra : motifs identiques à l'original, sauf le motif 11 et le motif final, qui tirent une gerbe à la fois au lieu de deux ; 24 lasers projetés au plus (32). Halo du grimoire au-dessus des boulettes.
- Boulettes : rondes dans le plan A (premier plan). Kunais, traits, croix et étoiles sont des sprites ; quand il n'en reste plus, la même image est posée dans le plan A au pas de 4 pixels (8 pour les lasers). Jamais remplacés par des boules.
- Galerie : texte de l'original remis sur 40 colonnes (« Asst. Professor »), dans la police du jeu.
- Fin : l'image occupe toute la largeur au lieu d'être encadrée par un fond ; 24 lignes sont coupées, en bas (ou en haut quand le bas porte un texte manuscrit, `CUT` dans `gen/end.py`), pour laisser la place au texte, remis en page sur 38 colonnes.
- Générique : espace en plein écran au lieu d'une fenêtre mobile, textes aux 3/4 et centrés, 36 particules (64) et 30 étoiles (48), pas de traînée derrière l'orbe.
- Bilan : « Completion » compte les niveaux joués depuis le niveau de départ choisi.
- Shinki, tirs allégés : phase 9, salves toutes les 5 images au lieu de 4 ; phase 10, colonnes extérieures et intérieures en alternance, leurs tirs décoratifs vers le haut une fois sur quatre. Boules limitées à 40 (63), 60 épées (63), 16 particules (64), lignes en pointillés et sans rémanence.
- Vagues, tirs à concentration (`eShoot`, `gatherUpdate`, `gatherDraw` ; type 1 de TH05) : anneau pâle de 8 points qui se referme en 32 images, puis salve depuis son centre même si l'ennemi est mort ; 8 anneaux au plus, les tirs en trop sont perdus, comme dans l'original. Au-delà de deux anneaux, un point sur deux par image, pour les sprites. Essai : `anneau7:0`.
- Niveau 6, vagues : anneaux de 8 au lieu de 16 dès que l'écran porte 40 boulettes, tirs automatiques suspendus au-delà de 90.
- Yumeko, dernier motif : anneaux de 10 boulettes au lieu de 18. Mini-boss 5 : anneaux de 11 au lieu de 16 ; 5 anneaux de 26 boulettes, un par image, au lieu de 5 de 32 d'un coup.
- Épées : 9 directions stockées, les autres en miroir ; 48 au plus (63).
- Couleurs du niveau 5 : la réduction n'utilise que les couleurs présentes dans chaque image (`propre()` dans `gen/th05.py`).
- Mai et Yuki seules : salves espacées pour tenir la vitesse, dessins conservés. Yuki phase 3 : une salve toutes les 3 images au lieu de 2 ; phase 9 : rayons de 6 boulettes au lieu de 8. Boules limitées à 40 (63). 
- Boulettes en ralentissement, virage, accélération ou rebond : traitées une image sur deux avec double pas (`youngUpdate`).
- Louise : fond bas d'un bleu fixe ; anneaux de la phase 5 étalés sur 5 images.
- Alice : petites boulettes à liseré vert (blanches, elles disparaissaient sur le ciel blanc) ; anneaux du tir rouge étalés sur 4 images et salve de 64 boulettes sur 2 ; poupées et bouclier chargés à la place des ennemis (`extra` dans `StageData`).
- Niveau 2 : 24 étoiles filantes au lieu de 64.
- Décor à l'échelle 1/2 (tuiles 16x16 -> 8x8), deux colonnes ajoutées en miroir de chaque côté.
- Bombes : décor animé de l'original (`gen/bombs.py`) ; il coûte des images pendant la bombe, 7 à 10 % pour Mima contre un boss.
- Nuages d'apparition (`fog*` dans `main.c` ; types 2 et 3 de TH05, vérifiés tir par tir) : mêmes durée, retard et décalage que l'original (17 images sans collision, départ avancé de 6 pas ou reculé de 3), mais un seul nuage dessiné par tir au lieu d'un par boulette. 200 boulettes en attente au plus, au-delà elles partent sans nuage.
- Impacts des tirs (`hitFx`, `hitsDraw`) : images d'origine de chaque personnage, 8x8. Étincelles (`spark`, `fxDraw`) sur les impacts, les ennemis détruits et le frôlement : 20 au plus (64), affichées une image sur deux avec les sprites restants, aucune nouvelle quand l'image précédente dépasse 88 % du temps. Essai : `impact:0`, `impact3:1`...
- Cercles fins (`circAdd`, `circDraw`) : poupées d'Alice, épées de Yumeko, entrée en solo de Mai ou Yuki ; en pointillés dans le plan A, sans sprite, 4 à la fois au plus. Essai : `cercle3:0`, `cercle4:1`, `cercle4:2`, `cercle5:3`.
- Gerbes d'étincelles (`sparkRing`) : fin des mini-boss et changement de phase de celui du niveau 2 (20 étincelles au lieu de 48 et 32), bombe de Marisa (20 toutes les 16 images au lieu de 24 toutes les 4). Essai : `effet:0`, `effet2:1`...
- Boulettes effacées par une bombe ou un changement de phase (`decStart`, `decDraw`) : images d'origine, 16 images de durée, dessinées dans le plan A au pas de 8 pixels ; une case déjà occupée n'est pas redessinée.
- Coût des nuages, impacts et étincelles : environ 2 % d'images perdues en plus contre Shinki et Yumeko (Normal). Cercles : presque rien, sauf Yumeko en Lunatic (phase 4 : 195 -> 257 images perdues sur 986, phase 7 : 206 -> 236 sur 998).
- Partie perdue : records puis bilan, comme TH05 (`lost` dans `ending.h`) : progression = images jouées hors boss sur 46 000 (Extra : 12 800), note x 7/8, commentaires réservés à la défaite. La page des scores par niveau n'y est pas montrée. Essai : `perdu:0`, `perdu7:1` ; `BOMBES=1` ou `2` pour les deux autres commentaires, `BOSS=1` pour perdre au boss.
- ROM : limite de 4 Mo (4 194 304 octets) ; menus, fins et records sont compilés en taille (`#pragma GCC optimize("Os")` dans `main.c`) pour garder environ 39 Ko libres. Vérifier la taille de `mdt5.bin` après chaque compilation.
- Paramètres repris de ReC98 (2026-12-24) : tous les motifs, vitesses, zones de contact (toucher un boss tue), jauge « dream », points, rang interne.
- Boulettes encore moins nombreuses que l'original, pour la vitesse : Yumeko phase 10 (10 par anneau au lieu de 18), Shinki phases 9 et 10, Yuki phases 3 et 9, mini-boss 5 (11 au lieu de 16, 26 au lieu de 32), mini-boss de l'Extra (anneaux de 9 au lieu de 18), Alice Extra motifs 11 et final (une gerbe à la fois) ; 240 boulettes au plus en Hard et Lunatic. Au plus 96 boulettes à la fois peuvent ralentir au départ (`NYD`) ; au-delà, elles partent directement à leur vitesse finale (le balayage de Louise n'est pas concerné : `sweepRay`).
- Motifs des boss et mini-boss relus un par un contre le code de TH05. Particularités de l'original gardées exprès : éventails pairs à pas impair resserrés d'un cran au milieu ; en Easy, longueur des files selon le dernier éventail tiré (`lastDs`) ; 220 boulettes au plus dans le balayage de Louise ; contact des flammes d'Alice 16 pixels plus bas que leur dessin ; laser de Mai figé si la série du duo change pendant qu'il est ouvert (essai `fige4`) ; boules de Mai et Yuki tirées même pendant une bombe ; ennemis encore présents gardés à l'arrivée d'un mini-boss.
- Ralentissements restants (part d'images perdues, Normal) : Yuki 17 %, Shinki 15 % (23 % en Lunatic), Yumeko 11 % (21 % en Lunatic), mini-boss de l'Extra 22 %, vagues de l'Extra 17 %, niveau 5 13 %, Alice Extra 14 %, ailleurs 10 % ou moins.
- Rythme : le jeu avance à 56,42 pas par seconde comme sur PC-98 (`cadence` dans `vint()`), en gardant une image affichée deux balayages environ toutes les 17 ; les retards de calcul se paient d'abord sur cette avance. En PAL (50 Hz), environ 12 % plus lent.
- Rangs Easy, Normal, Hard et Lunatic : ligne « Rank » des options.

## Musique
Les 23 morceaux de TH05, le logo, et les 84 morceaux des jeux 1 à 4 de la salle de musique d'origine (gauche/droite pour changer de jeu ; liste et titres dans `gen/musiques.txt`).
- Source : `gen/journaux/*.npz`, relevé tick par tick des écritures du vrai pilote PMD (PMDWin instrumenté, `journal.cpp`, `relever.py`) ; `gen/music.py` le convertit directement en flux XGM2 (`gen/xgm2.py`), dans `res/musiques.bin` : un paquet par jeu, batterie commune.
- `src/drv_xgm2.s` remplace le pilote de SGDK (sources et assemblage dans `gen/pilote/`) : la musique suit le timer B du YM2612, comme sur PC-98, au lieu des 60 images par seconde. Le drapeau du timer est relevé aussi entre les voies d'échantillons (`timerBPoll`), sinon des battements se perdent quand le jeu est chargé. Le tempo par défaut de PMD (timer B = 200) n'apparaît pas dans les relevés : `releve()` le pose.
- FM : cinq parties complètes. Quand il y en a six, les deux qui perdent le moins se partagent FM3 (deux opérateurs chacune) ; pour le titre, la sixième est jouée en échantillons. PSG 1-2 : parties SSG. Batterie entièrement en échantillons, plus de bruit PSG.
- Équilibre : `FMDB` (FM 3 dB sous l'original), `PSGA` (3 = 6 dB sous l'original, réglé à l'oreille sur WonderMega ; 1,5 serait l'égalité avec la FM), `BAT` (batterie) en tête de `gen/music.py`. Attention : `gen/rendu/vgm.exe` rend le convertisseur DAC 6 dB trop fort face à la FM (corrigé par `DAC`).
- Étalons : SSG à fond / sinus FM à fond = -8,8 dB sur une vraie carte PC-9801-86, -9,5 dB dans le rendu fmgen ; PSG de la Megadrive -9,0 dB (BizHawk).
- Mesurer : `BRUT=1 SON=0 bash test/son.sh dossier niveau:3300`, puis `gen/mesures/equilibre.py` (à copier près des rendus PC-98) : FM, PSG et batterie de la ROM face au PC-98. La batterie y paraît 2,5 dB trop forte : se fier à l'énergie calculée.
- Notes coincées : à la reprise d'une boucle, les notes encore tenues sont relâchées ; le pilote coupe toutes les voies à la pause et à l'arrêt.
- Perdu : notes SSG sous 109 Hz (quelques morceaux, signalés par `music.py`), mélange ton + bruit de trois morceaux.
- Vérifier : `REF=dossier bash test/ecoute.sh sortie 1900 titre:D1/OP j1_3:JP/DMUS/R_02` (salle de musique, comparée à un rendu PC-98 non fourni) ; `python -X utf8 test/taille_musique.py` : tailles. Versions précédentes : `gen/music_v1.py`, `gen/music_v2.py`.
- Mode shadow (`VDP_setHilightShadow`) : seulement sur le titre et la sélection des personnages. Case sans priorité sur les deux plans = luminosité de moitié ; `quantSH` (`gen/nuances.py`) choisit les cases. Sprites de la palette 3 : couleurs 14 et 15 interdites. `endScreen()` et `screenInit()` coupent le mode. Sélection : portraits non choisis = sprites sans priorité, donc assombris par la console. Essayé et écarté sur les fins (carrés visibles dans les feuillages).
- Fins : trois palettes par séquence d'images, 7 séquences (`SCR` et `variante()` dans `gen/end.py` : une image commune à plusieurs fins existe dans chacune) ; un fondu ne passe d'une séquence à l'autre que depuis le blanc uni ou le noir (vérifié à la génération). Dégradés : `gen/degrades.py` repère la trame d'origine, la refait en teintes continues et la rend par motifs 2x2 entre couleurs voisines ; grain, traits et personnages gardent le lissage simple. `end_cell` range la palette de chaque case sur 2 bits (`eCells()` dans `ending.h`). `plainFont()` recharge la police simple avant les textes des fins et du bilan, car le lettrage du HUD occupe sa place.
- Sélection : la marque « Cleared!! » d'origine (`SLCL.CDG`, échelle 1:1, contour noir ajouté) est fondue dans les tuiles du portrait par `clearMark()` ; comme dans TH05, elle suit la difficulté choisie. À gauche chez Marisa, à cause du texte. Essai : `bash test/run.sh fini:0`.
- Cartouche : il reste environ 39 Ko sans changement de banque.

## Bruitages
Ceux de `MIKO.EFC`, joués sur une vraie voie FM émulée puis convertis en échantillons 13,3 kHz (`res/se*.wav`).
- Un seul à la fois, avec les priorités, durées et déclencheurs de l'original ; pas de son au frôlement, comme dans TH05.
- La voie 6 ne fait plus de FM : XGM2 y mélange la batterie (PCM 1 et 2, cymbales sur 3) et les bruitages (PCM 3, prioritaires).
- `vblank()` dans `main.c` remplace la file DMA de SGDK, qui figeait le Z80 et coupait les échantillons environ 1,4 ms par image.
- Vérifier : `python test/bruitages.py enregistrement.wav` (enregistrer sans musique).
- Volumes : `.75` et `PLUS` dans `gen/sfx.py` ; le ramassage d'objet est monté de 7 dB de plus que les autres pour rester audible.
- Perdu : les aigus au-delà de 6,3 kHz ; pulsations des bombes de Reimu et Marisa recalées sur nos bombes plus courtes.

## Panneau de droite
`gen/hud.py` lit le lettrage 16x16 d'origine (version anglaise) dans `GAME.COM` -> `src/hud_data.h`. Il occupe la place de la police simple (tuiles 1440-1535) ; `ovPlain()` redessine les lettres sur fond noir pendant les dialogues. Tuiles 1998-2047 : croix et étoiles, puis barres.

## Textes en jeu
`src/overlay.h` : titres du niveau et de la musique, bonus, fondus entre niveaux, sans fond (ombre d'un pixel). Seuls les dialogues gardent un cadre noir (`dialog()`).

## Langues
Option « Language » : anglais, français, espagnol, portugais (du Brésil), japonais ; gardée dans la sauvegarde. Le HUD, les libellés du menu et l'écran des records restent en anglais, comme l'original.
- Français, espagnol, portugais : traductions depuis le patch anglais, dans `gen/lang/` (`*_dlg.txt`, `*_end.txt`, `ui.txt`, `cast.txt`), à relire ; `python -X utf8 gen/lang.py` signale les textes trop longs.
- Japonais : dialogues, fins, portraits et textes manuscrits d'origine, lus dans `../sourcejp` (jamais modifié ; extrait dans `../extraction/data/JP`). `jp_dlg.txt` ne sert que si ce dossier manque.
- Polices japonaises libres : k8x12 et Misaki (littlelimit.net, notices dans `gen/fonts`).
- Tests : `LG=1..4` (français, espagnol, portugais, japonais), modes `langue`, `dial[2-7]`, `relangue` ; `verrou:c` relit la sauvegarde de `fin:c` (ou `SRC=mal0`) et contrôle l'ouverture de l'Extra ; `RANG=0..3`.


## Pas encore fait
Essai sur une vraie console PAL. (Dans BizHawk à 50 Hz, `REG=2` devant `run.sh`, `demo.sh` ou `son.sh` : jeu 11 % plus lent, bien moins d'images perdues, tempo de la musique x 0,991, soit l'écart d'horloge ; mesure : `test/tempo.py`. Le jeu a été essayé sur une vraie WonderMega RG-M1.) Bombe pendant l'ouverture du ciel du niveau 2 : essayée sans défaut avec les quatre personnages (`ciel2:0:270`, le dernier nombre est l'image de la bombe, 250 à 320).
