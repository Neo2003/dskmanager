# ManageDsk Qt (portage Linux C++ / Qt6)

Réimplémentation libre de **ManageDsk v0.20** (gestionnaire de fichiers DSK Amstrad CPC)
en C++17 / Qt6 pour Linux, fidèle à l'interface et aux fonctions des captures d'écran.

## Fonctionnalités

- Interface française (FR / EN / ES) proche de l'original :
  - Table du catalogue : Nom Fichier, User, Lecture seule, Caché, Type, Taille
  - En-tête « Contenu du fichier DSK (Ko utilisés/libres : x/y) »
  - Ajouter / Exporter / Renommer / Supprimer fichier(s)
  - Import : Forcer BINAIRE / Forcer ASCII / Choix utilisateur
  - Export : Avec en-tête / Sans en-tête
  - Voir secteurs, Voir Directory, Voir fichier
  - Créer DSK, Lire DSK, Sauver DSK, Sauver sous
  - Permettre plus de 42 pistes, Utiliser deux fenêtres
  - Nettoyage automatique des en-têtes AMSDOS
- DSK standard et EXTENDED, simple/double face, jusqu'à 80 pistes (blocs 16 bits).
- Glisser-déposer d'un fichier `.dsk` sur la fenêtre pour l'ouvrir ; en mode deux panneaux, le DSK est chargé dans le panneau où il est déposé.
- Mode « Utiliser deux fenêtres » (comme l'original) : la fenêtre s'élargit et
  affiche deux panneaux DSK côte à côte, avec `Copier =>`, `Copier <=`,
  `Echanger` et `Comparer`.
- **Voir fichier** :
  - Mode hexadécimal
  - Mode listing (décodeur Locomotive BASIC complet : tokens 0x80–0xFE,
    fonctions 0xFF, variables, nombres, chaînes hex, flottants CPC, REM, etc.)
  - Mode désassemblé Z80 (jeu complet, préfixes CB/ED/DD/FD, IX/IY)
  - Mode Dams (annotation READ / WRITE / CALL / END)
  - Mode mémoire vidéo fidèle à l'original : rendu 640×400, modes 0/1/2,
    écran à plat, nombre de colonnes (1–128) et de lignes (1–200),
    offset, sauvegarde PNG
  - Sélecteur de couleur (16 stylos cliquables) sur une seule page :
    - à gauche : les **27 couleurs CPC** (table RGB ASIC exacte mesurée PicoGX,
      https://neo2003.github.io/PicoGX/ColorTable.html, avec n° BASIC, INKR,
      hex canonique et RGB ASIC)
    - à droite : **sélecteur 3D 12 bits CPC Plus** (HSV quantifié 4 bits/canal) :
      zone 2D X = clarté (gauche clair → droite vif), Y = obscurité (haut clair
      → bas noir) ; slider vertical à droite = teinte (piste arc-en-ciel réelle) ;
      chaque axe est indépendant et le glisser continue hors du contrôle
      (Y borné, X ignoré sur le slider de teinte) ; les 4096 combinaisons sont
      atteignables ; disposition verticale compacte et redimensionnable :
      carrés CPC 0–26 adaptatifs (FlowLayout + taille calculée pour tenir en
      largeur/hauteur), picker Plus carré centré avec les champs texte juste
      en dessous, aperçu étiré sur toute la largeur
    - en dessous : champs texte 0-15 pour Rouge/Vert/Bleu, champ **RGB**
      (3 hexa R,G,B) et champ **GRB** au format registre CPC Plus `0x0GRB`
      (G bits 11-8, R bits 7-4, B bits 3-0 ; composante 4 bits × 17)
      — sources : Arnold V Spec, Caprice32 asic.c, CPCWiki ASIC, Quasar/roudoudou
  - Saut de lignes 80 colonnes, adresse de début modifiable, « Sauver sous »
- **Informations sur un fichier** (double-clic ou clic droit) :
  - Nom, User, Type (BASIC / BASIC protégé / BINAIRE)
  - Lecture seule, Caché
  - Adresse début, Longueur, Point d'entrée (hex + décimal synchronisés)
  - Modification des attributs, du nom, du user et de l'en-tête AMSDOS
- **Voir Directory** : entrées brutes (User, Nom, Page, Taille, Blocs), affichage hexadécimal.
- **Voir secteurs** : liste des secteurs + dump hexadécimal.
- Mode ligne de commande compatible :
  - `-L<dsk>` lire, `-C` créer, `-A<fichier|motif>` ajouter, `-S<dsk>` sauver
  - `-I<chemin>/<NOM>/<TYPE>/<LOAD>/<ENTRY>` ajouter avec en-tête AMSDOS

## Interface Qt Designer (.ui)

L'interface complète est décrite dans des fichiers `.ui` éditables avec Qt Designer :
- `src/mainwindow.ui` — fenêtre principale (panneaux gauche/droite promus `DskPanel`, options globales)
- `src/dskpanel.ui` — panneau DSK (catalogue, boutons, import/export, chemin)
- `src/fileinfodialog.ui` — « Informations sur un fichier »
- `src/fileviewerdialog.ui` — « Voir fichier » (onglets hex/listing/désassemblé/vidéo)
- `src/directorydialog.ui` — « Voir Directory »
- `src/sectordialog.ui` — « Voir secteurs »

Ouvrir avec Designer (paquet `qt6-tools`) :
```sh
designer src/mainwindow.ui
```
Les widgets sont ensuite récupérés dans le code via `ui->...` (AUTOUIC de CMake).

## Compilation

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Dépendances : `qt6-base`, `cmake`, `g++` (C++17).

## Utilisation

```sh
./build/managedsk [fichier.dsk]
```

## Tests

- Catalogue, lecture/écriture de blocs, en-têtes AMSDOS (y compris non standard)
- Ajout / export / renommage / suppression / sauvegarde / relecture (aller-retour)
- Décodage BASIC et désassemblage Z80 vérifiés sur le DSK Commando (Elite Systems)
- Captures de contrôle : `/root/managedsk_qt_*.png`
