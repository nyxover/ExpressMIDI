# ExpressMIDI (VST3)

Plugin MIDI qui ajoute de l'expression aux notes entrantes, en temps réel :
bend d'approche, vibrato progressif, pression (CC11 ou Channel Pressure), timbre (CC74), léger humanize de vélocité.
Il produit du MIDI (pas d'audio) : tu gardes ton instrument habituel.

## Obtenir le .vst3 Windows
1. Crée un dépôt GitHub et pousse ce dossier (`git init && git add . && git commit -m init && git push`).
2. Onglet **Actions** → workflow *Build Windows VST3* (≈ 5-10 min) → télécharge l'artefact `ExpressMIDI-VST3-Windows`.
3. Copie le dossier `ExpressMIDI.vst3` dans `C:\Program Files\Common Files\VST3\`.

## Utilisation
Le plugin est déclaré comme instrument avec sortie MIDI (les hôtes gèrent mal les VST3 "MIDI FX").
- **Reaper** : place-le en FX sur la piste, il transforme directement le MIDI.
- **Ableton / FL Studio / Cubase** : mets-le sur une piste A (entrée = ton clip), puis une piste B avec ton synthé dont l'entrée MIDI = sortie du plugin.

## Paramètres
- **Mode** : Standard MIDI (bend partagé par canal, comportement mono-lead : la dernière note pilote) ou MPE (un canal par note, 2-16, avec message MCM).
- **Style** : Natural / Mellow / Expressive / Aggressive.
- **Intensity** : 0 = transparent, 1 = normal, 1.5 = marqué.
- **Bend Range** : doit être identique à celui de l'instrument cible (2 en standard ; 48 est courant en MPE). Le plugin envoie aussi le RPN correspondant.
- **Humanize** : variation aléatoire de vélocité, de phase et de vitesse du vibrato.

## Test du moteur
`g++ -std=c++17 tests/engine_test.cpp -o engine_test && ./engine_test`
