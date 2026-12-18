# ExpressMIDI

[![Build Windows VST3](https://github.com/nyxover/ExpressMIDI/actions/workflows/build-windows.yml/badge.svg)](https://github.com/nyxover/ExpressMIDI/actions/workflows/build-windows.yml)
![Format](https://img.shields.io/badge/format-VST3-blue)
![Plateforme](https://img.shields.io/badge/plateforme-Windows%20x64-lightgrey)
![JUCE](https://img.shields.io/badge/JUCE-8.0.6-orange)

Plugin **VST3 MIDI** qui ajoute de l'expression aux notes entrantes, en temps réel et sans latence.
Il produit du MIDI, pas d'audio : tu gardes ton synthé, ta librairie ou ton hardware habituels.

> Projet indépendant. Il s'inspire du concept d'« expression MIDI » mais n'est affilié à aucun produit commercial.

## Fonctionnalités

- **Bend d'approche** : la note démarre légèrement en dessous et glisse vers la hauteur juste.
- **Vibrato progressif** : apparaît après un délai, avec une montée douce.
- **Pression** : CC11 en mode standard, Channel Pressure en MPE.
- **Timbre** : CC74 (« slide ») en MPE.
- **Humanize** : variation aléatoire de vélocité, de phase et de vitesse du vibrato.
- **Mode MPE** : une note par canal (2 à 16), message MCM et pitch bend range envoyés automatiquement.
- **4 styles** : Natural, Mellow, Expressive, Aggressive.

## Installation (Windows)

### Option 1 : compilation locale

Prérequis : Visual Studio 2022 ou Build Tools (charge de travail « Développement Desktop en C++ »), [CMake](https://cmake.org/) et Git.

```bat
git clone https://github.com/nyxover/ExpressMIDI.git
cd ExpressMIDI
build-windows.bat
```

Lance `build-windows.bat` en administrateur pour qu'il copie `ExpressMIDI.vst3` dans `C:\Program Files\Common Files\VST3\`. Sans droits administrateur, il t'indique l'emplacement du plugin compilé. Le script propose la commande `winget` correspondante si un outil manque, et le premier lancement télécharge JUCE.

### Option 2 : artefact GitHub Actions

Le workflow [`build-windows.yml`](.github/workflows/build-windows.yml) compile le plugin à chaque push. Télécharge l'artefact `ExpressMIDI-VST3-Windows` depuis l'onglet **Actions**, puis copie le dossier `ExpressMIDI.vst3` dans `C:\Program Files\Common Files\VST3\`.

Relance ensuite ton DAW et rescanne les plugins VST3.

## Utilisation

Le plugin est déclaré comme **instrument avec sortie MIDI**, car la plupart des hôtes gèrent mal les VST3 « MIDI FX ».

| DAW | Mise en place |
|---|---|
| Reaper | Place-le en FX sur la piste : il transforme directement le MIDI. |
| Ableton Live, FL Studio, Cubase | Piste A : ExpressMIDI, avec ton clip MIDI en entrée. Piste B : ton synthé, avec pour entrée MIDI la sortie du plugin. |

Pour le MPE, active le mode MPE sur l'instrument cible et vérifie son réglage de pitch bend range.

## Paramètres

| Paramètre | Rôle |
|---|---|
| **Mode** | *Standard MIDI* : bend partagé par canal, comportement mono-lead (la dernière note pilote). *MPE* : un canal par note. |
| **Style** | Natural, Mellow, Expressive ou Aggressive. |
| **Intensity** | 0 = transparent, 1 = normal, 1.5 = marqué. |
| **Bend Range** | Doit être identique à celui de l'instrument cible (2 en standard, 48 courant en MPE). Le plugin envoie aussi le RPN correspondant, que certains synthés ignorent. |
| **Humanize** | 0 à 1, variation aléatoire de vélocité, de phase et de vitesse du vibrato. |

## Architecture

```
Source/
  ExpressionEngine.h   moteur pur C++ (sans JUCE) : voix, ticks de contrôle ~250 Hz, allocation MPE
  PluginProcessor.*    enveloppe JUCE : paramètres, conversion des événements MIDI
tests/
  engine_test.cpp      tests unitaires du moteur
```

Le moteur réagit à chaque note jouée (pas d'analyse anticipée, donc aucune latence). Le bend d'approche est envoyé juste avant le Note On, au même échantillon, pour que la note démarre à la bonne hauteur.

## Tests

```sh
g++ -std=c++17 tests/engine_test.cpp -o engine_test && ./engine_test
```

## Limites connues

- Windows x64 et VST3 uniquement pour l'instant.
- En mode standard, un seul bend par canal : les accords partagent l'expression de la dernière note.
- Le rendu par note en MPE dépend de l'hôte, du routage et de l'instrument récepteur.
- Interface générique JUCE, volontairement minimale.
- Le plugin n'a pas encore été validé dans un grand nombre de DAW.

## Soutien

☕ Soutenir le projet : https://ko-fi.com/nyxover
