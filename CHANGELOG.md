# Phase90 - historique des modifications

## 2.5.1 (25 déc. 2026)
- Une taille de fenêtre changée à la main (menu Plugin Size ou coin tiré à la souris) vaut tant que la session est ouverte, même si la fenêtre est fermée puis rouverte. Elle n'est plus enregistrée : à la réouverture du projet, la fenêtre est à la taille par défaut.

## 2.5.0 (25 déc. 2026)
- La fenêtre s'ouvre tout de suite à la bonne taille : la taille par défaut choisie, jamais une autre avant.
- Une taille changée dans une fenêtre (menu Plugin Size ou coin tiré à la souris) est gardée, à la taille exacte, et enregistrée avec le projet.
- Default Size : une taille par défaut pour ce plugin (This Plugin) ou pour tous les plugins NINE HANDS | DSP (All My Plugins). Le dernier choix gagne : il s'applique à toutes les fenêtres, dans tous les projets.
- Un preset rappelé ou une annulation ne change jamais la taille d'une fenêtre.

## 2.4.0 (25 déc. 2026)
- Presets dans un dossier : Load User Preset, Save User Preset et Preset Folder (clic sur la barre de presets ou clic droit) enregistrent et chargent autant de presets que voulu dans le dossier choisi, sous-dossiers compris. Un dossier par pédale, ou un seul pour toutes les pédales.
- Les anciens presets User 1 à 9 sont repris automatiquement dans ce dossier.
- Barre de presets : les flèches ◀ ▶ restent toujours affichées, même pendant un réglage, et parcourent les presets d'usine puis ceux du dossier.
- Le menu des presets s'ouvre centré sur la barre.
- L'écran des presets n'est plus jamais vide : le nom du preset reste affiché, suivi de « * » dès qu'un réglage a changé.
- Taille par défaut de la fenêtre : elle est gardée dans tous les cas (projet rouvert, chaîne ou preset rappelé), et les fenêtres déjà ouvertes la suivent.
- Menus communs avec une majuscule à chaque mot.

## 2.3.0 (25 déc. 2026)
- Son : les deux voicings se distinguent davantage. Block balaie plus large et plus agressif, Script garde un balayage plus resserré et des demi-tours plus doux en haut et en bas de la course.
- Son : la résonance de Block est désormais identique quelle que soit la fréquence d'échantillonnage du projet (44,1 à 192 kHz).
- Son : légère couleur du circuit qui augmente avec le niveau d'entrée ; le son reste propre à faible niveau.
- Pédale d'expression sur SPEED : la course de la pédale est apprise automatiquement (0 et 100 % atteints même si la pédale ne va pas jusqu'aux butées), avec de petites zones mortes aux extrémités.
- La vitesse affichée par le DAW pour SPEED correspond au voicing choisi (Script ou Block).
- Potard SPEED net pendant la rotation (plus de flou de mouvement), tour du potard et lumières plus nets à toutes les tailles et sur les écrans haute résolution.
- Ligne d'état : elle remplace le nom du preset d'un coup, sans fondu entre les deux textes.
- Noms des réglages et des menus avec une majuscule à chaque mot ; l'option des graduations qui pulsent est rangée à part du voicing dans Settings.
- Presets usine renommés : Slow Lead et Crunch Swirl.
- Menus : « (Default) », « (Empty) », « (Overwrite) » et « Default Size » avec majuscules.
- Compilation locale : build_windows.bat et build_macos.sh (JUCE téléchargé sans git, ou dossier JUCE à côté du projet).

## 2.2.2 (20 déc. 2026)
- Nom de fabricant « Nine Hands DSP » au lieu de « NINE HANDS | DSP » : REAPER range désormais le plugin dans le dossier « Nine Hands DSP » (il coupait l'ancien nom au « | » et affichait « NINE HANDS »). Les projets existants retrouvent le plugin normalement.

## 2.2.1 (30 nov. 2026)
- Clic droit dans les champs de texte : meme menu que les autres clics droits du plugin, meme taille de fenetre et de police (avant : menu JUCE agrandi par le zoom de l'interface ou sans le design du plugin).
- Taille de la fenetre : a chaque ouverture d'un projet, d'une chaine ou d'un preset, la fenetre s'ouvre a la taille par defaut choisie (clic droit > Plugin size > Default size). Une taille choisie pour une seule fenetre reste valable jusqu'a la fermeture de REAPER.

