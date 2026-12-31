RC - 1/10 radio-controlled car simulation
=========================================

English below. Version française plus bas (cherchez "FRANÇAIS").


==============================================================================
ENGLISH
==============================================================================

THE GAME IN SHORT
-----------------
Drive 1/10 radio-controlled cars on an indoor track, against the clock.
  - Physically simulated cars: suspension, tires, differentials, motor.
  - Several cars: off-road buggies, and LEGO models turned into RC cars.
  - A track editor: draw your own track and drive it at once.
  - Lap timer, three cameras, and an AI that can drive the car for you.
  - Xbox controller, RC radio plugged in by USB, or keyboard.

QUICK START
-----------
1. Start RC.exe. It compiles its shaders first, so this can take a moment.
2. Plug in a controller, or turn the keyboard on: main menu (three bars, top
   left) > Options > "Drive with the arrow keys". IT IS OFF AT FIRST.
3. Drive across the start line: the lap timer starts.
4. Press R if the car is stuck or on its roof.

WHAT YOU NEED
-------------
  - Windows 10 or 11, 64-bit, and an up-to-date graphics driver.
  - A DirectX 12 graphics card with mesh shaders. An NVIDIA RTX card is needed
    for the full image (raytracing and DLSS). On other cards the game shows
    plain colours, without lighting.

KEYS
----
  Up / Down          throttle / brake, then reverse   (once turned on)
  Left / Right       steering                         (once turned on)
  R                  put the car back on the track
  I                  AI driver on / off
  H                  car information: next display, then hidden
  W A S D or Z Q S D move the camera (driver view and on-board view)
  Space / Shift      move the camera up / down
  Mouse wheel        speed of these camera moves
  F1                 show / hide the editor
  F2                 stop / play
  Esc                close the track editor, otherwise QUIT THE GAME

XBOX CONTROLLER, AS SHIPPED
---------------------------
  Right stick        steering
  LT                 throttle
  RT                 brake, then reverse
  A                  put the car back on the track
To change this, see "Setting up a controller".


--- DETAILS ------------------------------------------------------------------

SETTING UP A CONTROLLER OR AN RC RADIO
--------------------------------------
Everything is in the editor's "Controller" window.

1. Plug the controller in. An RC radio must be in USB joystick mode.
2. Press F1 to show the editor, then open the menu View > Controller.
3. Tick "Drive with a controller".
4. device: "Auto (first found)" suits most people. With several devices, pick
   yours in the list. Click Rescan if it is missing.
   "Raw input" shows the axes and buttons move: a good test of the device.
5. Steering: click Detect, then push the control to the RIGHT.
   Throttle: click Detect, then push the control FORWARD (full throttle).
   Xbox triggers: do not use Detect, choose the axis "RT - LT" in the list. RT
   then accelerates and LT brakes; tick "invert" for the opposite.
6. Reset car: click Detect, then press the button you want.
7. RC radio, or a control that does not reach its ends or rest at zero: click
   Calibrate, move steering and throttle to both ends a few times, let go,
   then click Done. Do this after Detect, which clears the calibration.
8. Fine tuning, for each axis:
     invert     swaps the two directions
     deadzone   ignores small moves around the centre. Raise it if the car
                steers or creeps by itself
     expo       softens the control around the centre. 0 is linear
9. Check the "steering" and "throttle" bars at the bottom: right and throttle
   must fill the bar to the right.
10. Menu File > Save Project, or these settings are lost when you quit.
    F1 hides the editor again.

"Defaults" gives the usual layout. Xbox: left stick steers, RT accelerates,
LT brakes, Y resets the car. Xbox controllers and radios each keep their own
settings.

SETTING UP THE KEYBOARD
-----------------------
Main menu > Options > Keyboard. No editor needed, and it saves itself.
  Drive with the arrow keys   on / off. R works either way.
  Throttle ramp               time to reach full throttle. Longer means less
                              wheelspin, 0 is instant.
  Steering ramp               time to reach full steering. Longer is smoother,
                              0 is instant.
With a controller plugged in too, the arrow keys win while you hold them.
If the keys stop answering after a click in a window, click on the scene.

THE BUTTONS, TOP LEFT
---------------------
  Main menu      Options, Street level (race in a neighbourhood), Car setup,
                 Exit
  Cars           choose a car. Meanwhile, drag with the left button to turn
                 around the car, and use the wheel to zoom. Click LEGO's
                 section name to unfold its cars.
  Track editor   see below
  Camera         driver view > on board > chase

CAMERAS
-------
  Driver view    you stand beside the track, as in real RC. Move with WASD.
  On board       the camera rides on the car. WASD and a left drag place it.
  Chase          the camera follows behind the car.
Options > Chase camera sets the field of view when the car is near and when it
is far, and how far ahead of the car the driver view looks.

LAP TIMER, TOP RIGHT
--------------------
  - It shows the current lap, the best, the average and the last ten laps.
  - A lap counts only if you go through every checkpoint, in order.
  - R puts the car back at the last checkpoint. The lap goes on: you only lose
    time. Before the first crossing of the line, the car is righted on the spot.
  - Crossing the line backwards cancels the lap.
  - Options > "Next checkpoint line" draws a green line where to go next.
  - The Reset button clears the times. They are not kept when you quit.

CAR INFORMATION, BOTTOM LEFT
----------------------------
H or a click changes the display: speed, then motor speed and current, then
the slipper clutch and the grip of each tire (green holds, gold is the limit,
red slides).

AI DRIVER
---------
Press I: the AI drives your car around the track. Press I again to take the
car back. Options > "AI cars" adds up to 7 opponents, on a track with a start
line. "Difficulty" sets how fast they take the corners and how often they make
a mistake: Easy spoils about every other lap, Expert makes none on purpose. Cars
pass through each other.
The AI learns a track by driving it: slower before the places where it crashed,
faster where nothing happened. On a new track it does so during the first race,
slowly and with many crashes. Later races only use what it learned. A warning
stays on screen until the track had a proper learning session.
To run one, choose "AI learning" in the main menu: every car starts from nothing
and learns, for 10 minutes of driving or more. The speeds of each car's best lap
are kept. It runs faster than real time, without raytracing, when VSync is off.
The line on the track shows the speeds: green is flat out, blue half, red
slowest. Stop with the same button, or I.

TRACK EDITOR
------------
Tools, on the left:
  Edit           drag a point to move it, drag the line to add one, right-click
                 to delete. Shift + wheel on a point: road width there.
  Draw           click point by point, then the first one to close the loop
  Jumps          click the road to add one: tabletop, kicker, double, bump,
                 whoops or steps. Its size is set on the right.
  Walls          click a wall to change its type
  Ruler          measure a distance
  Then           new drawing, centre on the carpet, undo (Ctrl+Z), save, load
Settings, on the right: road width, borders (battens, ropes, fire hoses), curbs,
surface (carpet, astro turf, clay, dirt, dusty) and the style of the gym.
  - The surface changes the look and the bumps. The grip is a car setting:
    Car setup > Tires & body > surface.
  - Red circles on the drawing show two turns too close to each other to fit.
  - Your tracks are the .track files in project\Tracks. Copy them there to
    share them.
  - The game always starts on the same track: load yours again from the editor.
    The gym's style is not part of a saved track.

CAR SETUP
---------
Main menu > Car setup opens the editor on the real settings of an RC car:
springs, oils, camber, gearing, differentials, motor, speed control, tires...
Changes apply at once, while driving.
"Save setup..." and "Load setup..." keep them in a file. Without this, the car
gets its own setup back the next time you choose it.

THE EDITOR (F1)
---------------
This is the engine's full editor. File > Save World and Ctrl+S write the scene:
over the one the game starts with, unless you give another name. Keep a copy of
the "project" folder before you experiment.

IF SOMETHING GOES WRONG
-----------------------
  - The game does not start, or the image is wrong: try the shortcut
    "RC noRT noDLSS", or start  RC.exe -noRT -noDLSS . The image is simpler.
  - The car does not move: turn the arrow keys on in the Options, or check the
    bars of the Controller window. Also check that the AI is off (I) and that
    the game is not stopped (F2).
  - Window size: with the game closed, edit windowWidth, windowHeight and
    fullscreen (0 or 1) in project\RC.seedproj with Notepad.
  - The folder can be moved, but keep everything in it together: RC.exe needs
    the .dll files beside it and the bin, shaders and project folders.


==============================================================================
FRANÇAIS
==============================================================================

LE JEU EN BREF
--------------
Pilotez des voitures radiocommandées 1/10 sur une piste en salle, contre la
montre.
  - Voitures simulées physiquement : suspensions, pneus, différentiels, moteur.
  - Plusieurs voitures : des buggys tout-terrain, et des modèles LEGO
    transformés en voitures RC.
  - Un éditeur de piste : dessinez votre piste et roulez dessus aussitôt.
  - Chronomètre, trois caméras, et une IA qui peut conduire à votre place.
  - Manette Xbox, radiocommande branchée en USB, ou clavier.
Les menus du jeu sont en anglais : leurs noms sont repris tels quels ici.

POUR COMMENCER
--------------
1. Lancez RC.exe. Il compile d'abord ses shaders, ce qui peut prendre un moment.
2. Branchez une manette, ou activez le clavier : menu principal (trois barres,
   en haut à gauche) > Options > "Drive with the arrow keys".
   IL EST DÉSACTIVÉ AU DÉPART.
3. Franchissez la ligne de départ : le chronomètre démarre.
4. Appuyez sur R si la voiture est coincée ou sur le toit.

CONFIGURATION NÉCESSAIRE
------------------------
  - Windows 10 ou 11, 64 bits, et un pilote graphique à jour.
  - Une carte graphique DirectX 12 avec mesh shaders. Il faut une carte NVIDIA
    RTX pour l'image complète (raytracing et DLSS). Sur les autres cartes, le
    jeu affiche des couleurs simples, sans éclairage.

TOUCHES
-------
  Haut / Bas         accélérer / freiner, puis reculer  (une fois activées)
  Gauche / Droite    direction                          (une fois activées)
  R                  remettre la voiture en piste
  I                  pilote IA oui / non
  H                  infos de la voiture : affichage suivant, puis masqué
  Z Q S D ou W A S D déplacer la caméra (vue pilote et vue embarquée)
  Espace / Maj       monter / descendre la caméra
  Molette            vitesse de ces déplacements de caméra
  F1                 afficher / masquer l'éditeur
  F2                 arrêter / reprendre
  Échap              fermer l'éditeur de piste, sinon QUITTER LE JEU

MANETTE XBOX, RÉGLAGE FOURNI
----------------------------
  Stick droit        direction
  LT                 accélérer
  RT                 freiner, puis reculer
  A                  remettre la voiture en piste
Pour le changer, voir "Régler une manette".


--- DÉTAILS ------------------------------------------------------------------

RÉGLER UNE MANETTE OU UNE RADIOCOMMANDE
---------------------------------------
Tout se passe dans la fenêtre "Controller" de l'éditeur.

1. Branchez la manette. Une radiocommande doit être en mode joystick USB.
2. Appuyez sur F1 pour afficher l'éditeur, puis ouvrez le menu
   View > Controller.
3. Cochez "Drive with a controller".
4. device : "Auto (first found)" convient le plus souvent. Avec plusieurs
   appareils, choisissez le vôtre dans la liste. S'il n'y est pas, cliquez sur
   Rescan. "Raw input" montre les axes et les boutons bouger : c'est un bon
   test de l'appareil.
5. Steering (direction) : cliquez sur Detect, puis poussez la commande à DROITE.
   Throttle (gaz) : cliquez sur Detect, puis poussez la commande EN AVANT (plein
   gaz).
   Gâchettes Xbox : n'utilisez pas Detect, choisissez l'axe "RT - LT" dans la
   liste. RT accélère alors et LT freine ; cochez "invert" pour l'inverse.
6. Reset car (remise en piste) : cliquez sur Detect, puis appuyez sur le bouton
   voulu.
7. Radiocommande, ou commande qui n'atteint pas ses butées ou ne revient pas à
   zéro : cliquez sur Calibrate, amenez plusieurs fois la direction et les gaz
   aux deux butées, relâchez, puis cliquez sur Done. Faites-le après Detect, qui
   efface la calibration.
8. Réglages fins, pour chaque axe :
     invert     inverse les deux sens
     deadzone   ignore les petits mouvements autour du centre. Augmentez-la si
                la voiture tourne ou avance toute seule
     expo       adoucit la commande autour du centre. 0 est linéaire
9. Vérifiez les barres "steering" et "throttle" en bas : la droite et les gaz
   doivent remplir la barre vers la droite.
10. Menu File > Save Project, sinon ces réglages sont perdus en quittant.
    F1 masque de nouveau l'éditeur.

"Defaults" donne la disposition habituelle. Xbox : direction au stick gauche, RT
accélère, LT freine, Y remet la voiture en piste. Les manettes Xbox et les
radiocommandes gardent chacune leurs réglages.

RÉGLER LE CLAVIER
-----------------
Menu principal > Options > Keyboard. Pas besoin de l'éditeur, et la sauvegarde
est automatique.
  Drive with the arrow keys   conduite aux flèches, oui / non. R marche dans les
                              deux cas.
  Throttle ramp               temps pour arriver à plein gaz. Plus long, les
                              roues patinent moins ; 0 est immédiat.
  Steering ramp               temps pour braquer à fond. Plus long, c'est plus
                              doux ; 0 est immédiat.
Si une manette est aussi branchée, les flèches l'emportent tant qu'elles sont
enfoncées.
Si les touches ne répondent plus après un clic dans une fenêtre, cliquez sur la
scène.

LES BOUTONS, EN HAUT À GAUCHE
-----------------------------
  Main menu      Options, Street level (course dans un quartier), Car setup
                 (réglages de la voiture), Exit (quitter)
  Cars           choisir une voiture. Pendant ce temps, glissez avec le bouton
                 gauche pour tourner autour, et zoomez avec la molette. Cliquez
                 sur le nom de la section LEGO pour déplier ses voitures.
  Track editor   éditeur de piste, voir plus bas
  Camera         vue pilote > embarquée > poursuite

CAMÉRAS
-------
  Vue pilote     vous êtes au bord de la piste, comme en vraie RC. Déplacez-vous
                 avec ZQSD.
  Embarquée      la caméra est sur la voiture. ZQSD et un glissement avec le
                 bouton gauche la placent.
  Poursuite      la caméra suit la voiture.
Options > Chase camera règle le champ de vision quand la voiture est près et
quand elle est loin, et de combien la vue pilote regarde devant la voiture.

CHRONOMÈTRE, EN HAUT À DROITE
-----------------------------
  - Il affiche le tour en cours, le meilleur, la moyenne et les dix derniers.
  - Un tour ne compte que si vous passez tous les points de contrôle, dans
    l'ordre.
  - R remet la voiture au dernier point de contrôle. Le tour continue : vous ne
    perdez que du temps. Avant le premier passage de la ligne, la voiture est
    redressée sur place.
  - Franchir la ligne à l'envers annule le tour.
  - Options > "Next checkpoint line" trace une ligne verte au prochain passage.
  - Le bouton Reset efface les temps. Ils ne sont pas gardés en quittant.

INFOS DE LA VOITURE, EN BAS À GAUCHE
------------------------------------
H ou un clic change l'affichage : la vitesse, puis le régime et le courant du
moteur, puis le slipper (embrayage) et l'adhérence de chaque pneu (vert : il
tient, doré : à la limite, rouge : il glisse).

PILOTE IA
---------
Appuyez sur I : l'IA conduit votre voiture autour de la piste. Appuyez encore
sur I pour reprendre la voiture. Options > "AI cars" ajoute jusqu'à 7
adversaires, sur une piste qui a une ligne de départ. "Difficulty" règle leur
vitesse en virage et la fréquence de leurs erreurs : Easy gâche environ un tour
sur deux, Expert n'en fait aucune exprès. Les voitures passent les unes à travers
les autres.
L'IA apprend une piste en y roulant : moins vite avant les endroits où elle a eu
un accident, plus vite là où tout s'est bien passé. Sur une nouvelle piste, elle
le fait pendant la première course, doucement et avec beaucoup d'accidents. Les
courses suivantes utilisent seulement ce qu'elle a appris. Un avertissement reste
à l'écran tant que la piste n'a pas eu une vraie séance d'apprentissage.
Pour en lancer une, choisissez "AI learning" dans le menu principal : toutes les
voitures repartent de zéro et apprennent, pendant 10 minutes de conduite ou plus.
Les vitesses du meilleur tour de chaque voiture sont gardées.
C'est plus rapide que le temps réel, sans raytracing, quand la VSync est coupée. La ligne sur la
piste montre les vitesses : vert à fond, bleu à moitié, rouge le plus lent.
Arrêtez avec le même bouton, ou I.

ÉDITEUR DE PISTE
----------------
Outils, à gauche :
  Edit           glissez un point pour le déplacer, glissez la ligne pour en
                 ajouter un, clic droit pour supprimer. Maj + molette sur un
                 point : largeur de la route à cet endroit.
  Draw           cliquez point par point, puis sur le premier pour fermer la
                 boucle
  Jumps          cliquez sur la route pour ajouter un saut : table, tremplin,
                 double, bosse, whoops (série de bosses) ou marches. Ses
                 dimensions se règlent à droite.
  Walls          cliquez sur un mur pour changer son type
  Ruler          mesurer une distance
  Ensuite        nouveau dessin, centrer sur la moquette, annuler (Ctrl+Z),
                 enregistrer, charger
Réglages, à droite : largeur de la route, bordures (tasseaux, cordes, tuyaux de
pompier), vibreurs, surface (moquette, gazon synthétique, argile, terre,
poussière) et style du gymnase.
  - La surface change l'aspect et les bosses. L'adhérence est un réglage de la
    voiture : Car setup > Tires & body > surface.
  - Des cercles rouges sur le dessin signalent deux virages trop rapprochés.
  - Vos pistes sont les fichiers .track du dossier project\Tracks. Copiez-les
    pour les partager.
  - Le jeu démarre toujours sur la même piste : rechargez la vôtre depuis
    l'éditeur. Le style du gymnase n'est pas enregistré avec la piste.

RÉGLAGES DE LA VOITURE
----------------------
Menu principal > Car setup ouvre l'éditeur sur les vrais réglages d'une voiture
RC : ressorts, huiles, carrossage, rapports, différentiels, moteur, variateur,
pneus... Les changements s'appliquent tout de suite, en roulant.
"Save setup..." et "Load setup..." les gardent dans un fichier. Sans cela, la
voiture reprend ses réglages d'origine la prochaine fois que vous la choisissez.

L'ÉDITEUR (F1)
--------------
C'est l'éditeur complet du moteur. File > Save World et Ctrl+S écrivent la
scène : par-dessus celle du démarrage, sauf si vous donnez un autre nom. Gardez
une copie du dossier "project" avant de faire des essais.

EN CAS DE PROBLÈME
------------------
  - Le jeu ne démarre pas, ou l'image est mauvaise : essayez le raccourci
    "RC noRT noDLSS", ou lancez  RC.exe -noRT -noDLSS . L'image est plus simple.
  - La voiture n'avance pas : activez les flèches dans les Options, ou regardez
    les barres de la fenêtre Controller. Vérifiez aussi que l'IA est coupée (I)
    et que le jeu n'est pas arrêté (F2).
  - Taille de la fenêtre : jeu fermé, modifiez windowWidth, windowHeight et
    fullscreen (0 ou 1) dans project\RC.seedproj avec le Bloc-notes.
  - Le dossier peut être déplacé, mais gardez tout son contenu ensemble : RC.exe
    a besoin des fichiers .dll à côté de lui et des dossiers bin, shaders et
    project.
