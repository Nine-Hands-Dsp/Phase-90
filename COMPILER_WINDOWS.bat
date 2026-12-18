@echo off
setlocal
chcp 65001 >nul
rem ==========================================================================
rem  PHASE 90 (NINE HANDS | DSP) - compilation locale du VST3 sous Windows
rem  Prerequis : CMake 3.22+, Git, Visual Studio 2022 (ou Build Tools 2022)
rem              avec la charge de travail "Developpement Desktop en C++".
rem  JUCE 8.0.15 est telecharge automatiquement au premier lancement.
rem  Pour utiliser un JUCE deja present :  set JUCE_DIR=C:\chemin\vers\JUCE
rem ==========================================================================
cd /d "%~dp0"

where cmake >nul 2>nul || (echo [ERREUR] CMake introuvable. Installez-le : https://cmake.org/download/ & pause & exit /b 1)
where git   >nul 2>nul || (echo [ERREUR] Git introuvable. Installez-le : https://git-scm.com/download/win & pause & exit /b 1)

set "JUCEARG="
if defined JUCE_DIR set "JUCEARG=-DJUCE_DIR=%JUCE_DIR%"

echo.
echo === Configuration (Visual Studio 2022, x64) ===
cmake -B build -G "Visual Studio 17 2022" -A x64 %JUCEARG%
if errorlevel 1 (echo [ERREUR] Configuration impossible. & pause & exit /b 1)

echo.
echo === Compilation (Release) ===
cmake --build build --config Release --parallel
if errorlevel 1 (echo [ERREUR] La compilation a echoue. & pause & exit /b 1)

set "OUT=%~dp0VST3"
if exist "%OUT%\Phase 90.vst3" rmdir /s /q "%OUT%\Phase 90.vst3"
mkdir "%OUT%" 2>nul
xcopy /e /i /y "build\Phase90_artefacts\Release\VST3\Phase 90.vst3" "%OUT%\Phase 90.vst3" >nul

echo.
echo === Termine ===
echo Le plugin est ici : "%OUT%\Phase 90.vst3"
echo Copiez-le dans C:\Program Files\Common Files\VST3\ puis relancez un scan dans Reaper.
echo (Pour l'installer directement : relancez ce fichier en tant qu'administrateur avec l'option /install)
if /i "%~1"=="/install" (
  xcopy /e /i /y "%OUT%\Phase 90.vst3" "C:\Program Files\Common Files\VST3\Phase 90.vst3" >nul && echo Installe dans C:\Program Files\Common Files\VST3\
)
pause
