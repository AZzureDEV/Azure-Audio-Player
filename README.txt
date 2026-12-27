# AZzureAudio

Petit lecteur audio pour Windows 11 (C++ / Win32 / GDI+ / libmpv) : fenêtre translucide, thème clair/sombre,
pochette, liste de lecture, aléatoire, boucle, vitesse 0.25x à 3x ou libre, clic droit sur un disque ou un dossier.

## Installation
Lancer `AZzureAudio-Setup-x64.exe` ou `AZzureAudio-Setup-arm64.exe` (disponible dans les Releases). Aucune connexion nécessaire.

## Compilation (Linux, Ubuntu)
1. `sudo apt install g++-mingw-w64-x86-64 nsis p7zip-full`, plus llvm-mingw (https://github.com/mstorsjo/llvm-mingw) pour ARM64 ``
2. Télécharger les fichiers `mpv-dev-x86_64-…` et `mpv-dev-aarch64-…` (.7z) depuis
   https://github.com/shinchiro/mpv-winbuild-cmake/releases/tag/20261210
3. Mettre chaque `libmpv-2.dll` dans `build/x64/` et `build/arm64/`
4. `./build.sh` : les installeurs sont créés dans `dist/`

## Licence
GPL-3.0 (voir `LICENSE`). Utilise libmpv (projet mpv, https://github.com/mpv-player/mpv),
build Windows de shinchiro/mpv-winbuild-cmake.
