#!/bin/bash
# PHASE 90 (NINE HANDS | DSP) - compilation locale du VST3 sous macOS (binaire universel)
# Prerequis : Xcode (ou Command Line Tools) et CMake 3.22+ (brew install cmake)
cd "$(dirname "$0")"
cmake -B build -G Xcode ${JUCE_DIR:+-DJUCE_DIR="$JUCE_DIR"} || exit 1
cmake --build build --config Release --parallel || exit 1
mkdir -p VST3 && rm -rf "VST3/Phase 90.vst3" && cp -R "build/Phase90_artefacts/Release/VST3/Phase 90.vst3" VST3/
echo "Plugin : $(pwd)/VST3/Phase 90.vst3  ->  copiez-le dans ~/Library/Audio/Plug-Ins/VST3/"
