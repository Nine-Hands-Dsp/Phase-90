@echo off
setlocal
chcp 65001 >nul
rem ==========================================================================
rem  Phase 90 - compilation locale du VST3 sous Windows
rem  Prerequis : CMake 3.22+, Visual Studio 2022 (ou Build Tools 2022) avec
rem              la charge de travail "Developpement Desktop en C++".
rem  JUCE 8.0.15 : dossier JUCE\ a cote de ce fichier, ou JUCE_DIR, sinon
rem  telechargement automatique (archive zip, git n'est pas necessaire).
rem  Resultat : dist\Phase 90.vst3   -   "build_windows.bat install" copie aussi
rem  le plugin dans C:\Program Files\Common Files\VST3 (lancer en administrateur).
rem ==========================================================================
cd /d "%~dp0"

where cmake >nul 2>nul || (echo [ERREUR] CMake introuvable : https://cmake.org/download/ & pause & exit /b 1)

set "HERE=%~dp0"
if not "%HERE:~200,1%"=="" echo [ATTENTION] Chemin tres long : rapprochez le dossier de la racine du disque (limite Windows de 260 caracteres).

rem restes d'une configuration ratee
if exist "build\_deps\juce-subbuild" rmdir /s /q "build\_deps\juce-subbuild"

set "JUCEARG="
if defined JUCE_DIR set "JUCEARG=-DJUCE_DIR=%JUCE_DIR%"

echo.
echo === Configuration (Visual Studio 2022, x64) ===
cmake -B build -G "Visual Studio 17 2022" -A x64 %JUCEARG%
if errorlevel 1 (echo [ERREUR] Configuration impossible. & pause & exit /b 1)

echo.
echo === Compilation (Release) ===
cmake --build build --config Release --parallel --target Phase90_VST3
if errorlevel 1 (echo [ERREUR] La compilation a echoue. & pause & exit /b 1)

if exist "dist\Phase 90.vst3" rmdir /s /q "dist\Phase 90.vst3"
mkdir dist 2>nul
xcopy /e /i /y /q "build\Phase90_artefacts\Release\VST3\Phase 90.vst3" "dist\Phase 90.vst3" >nul
echo.
echo === Termine : "%~dp0dist\Phase 90.vst3" ===

if /i "%~1"=="install" (
  xcopy /e /i /y /q "dist\Phase 90.vst3" "C:\Program Files\Common Files\VST3\Phase 90.vst3" >nul && echo Installe dans C:\Program Files\Common Files\VST3\ || echo [ERREUR] Installation impossible : lancez en administrateur.
)
if /i not "%~2"=="nopause" pause
