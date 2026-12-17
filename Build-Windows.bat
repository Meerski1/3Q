@echo off
rem Builds 3Q and its installer on your own PC.
rem Needs: Visual Studio 2022 (Desktop development with C++), CMake, Git, Inno Setup 6.
cd /d "%~dp0"

echo === Building 3Q (first time takes a few minutes) ===
cmake -B build || goto :fail
cmake --build build --config Release || goto :fail

set ISCC="%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if not exist %ISCC% (
  echo.
  echo Plugin built: build\ThreeQ_artefacts\Release\VST3\3Q.vst3
  echo Install Inno Setup 6 from jrsoftware.org to also make 3Q-Setup.exe
  pause
  exit /b 0
)

echo === Making installer ===
%ISCC% installer\3Q.iss || goto :fail
echo.
echo Done! Run installer\Output\3Q-Setup.exe to install 3Q.
start "" "installer\Output"
pause
exit /b 0

:fail
echo.
echo Build failed. Scroll up to see the error.
pause
exit /b 1
