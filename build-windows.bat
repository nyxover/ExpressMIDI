@echo off
setlocal
cd /d "%~dp0"

where cmake >nul 2>nul
if errorlevel 1 goto :nocmake
where git >nul 2>nul
if errorlevel 1 goto :nogit

echo === Configuration ===
cmake -B build -A x64
if errorlevel 1 goto :err
echo === Compilation Release ===
cmake --build build --config Release --target ExpressMIDI_VST3
if errorlevel 1 goto :err

set "SRC=%~dp0build\ExpressMIDI_artefacts\Release\VST3\ExpressMIDI.vst3"
set "DST=%CommonProgramFiles%\VST3\ExpressMIDI.vst3"
echo === Installation dans %DST% ===
xcopy "%SRC%" "%DST%\" /E /I /Y >nul
if errorlevel 1 goto :nocopy
echo OK : ExpressMIDI est installe. Relance ton DAW et rescanne les plugins VST3.
exit /b 0

:nocmake
echo CMake introuvable. Installe-le avec : winget install Kitware.CMake
exit /b 1
:nogit
echo Git introuvable. Installe-le avec : winget install Git.Git
exit /b 1
:nocopy
echo Copie impossible, relance ce fichier en administrateur.
echo Le plugin compile se trouve ici : %SRC%
exit /b 1
:err
echo Echec de la compilation.
echo Il faut Visual Studio 2022 ou Build Tools avec la charge de travail "Developpement Desktop en C++".
echo Installation : winget install Microsoft.VisualStudio.2022.BuildTools --override "--passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
exit /b 1
