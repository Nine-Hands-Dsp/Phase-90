#!/bin/bash
# Phase 90 - compilation locale du VST3 sous macOS (binaire universel Apple Silicon + Intel)
# Prerequis : Xcode (ou Command Line Tools) et CMake 3.22+ (brew install cmake)
# Resultat : dist/Phase 90.vst3   -   "./build_macos.sh install" le copie aussi dans ~/Library/Audio/Plug-Ins/VST3
set -e
cd "$(dirname "$0")"
cmake -B build -G Xcode ${JUCE_DIR:+-DJUCE_DIR="$JUCE_DIR"}
cmake --build build --config Release --parallel --target Phase90_VST3
mkdir -p dist && rm -rf "dist/Phase 90.vst3" && cp -R "build/Phase90_artefacts/Release/VST3/Phase 90.vst3" dist/
if [ "$1" = "install" ]; then
  mkdir -p ~/Library/Audio/Plug-Ins/VST3 && rm -rf ~/Library/Audio/Plug-Ins/VST3/"Phase 90.vst3"
  cp -R "dist/Phase 90.vst3" ~/Library/Audio/Plug-Ins/VST3/ && xattr -cr ~/Library/Audio/Plug-Ins/VST3/"Phase 90.vst3" || true
fi
echo "Termine : $(pwd)/dist/Phase 90.vst3"
