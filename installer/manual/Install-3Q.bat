@echo off
rem Backup installer: copies 3Q.vst3 into the standard Windows VST3 folder.
rem Use this only if 3Q-Setup.exe won't run.

net session >nul 2>&1
if %errorlevel% neq 0 (
  echo Asking Windows for permission to install...
  powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
  exit /b
)

set "DEST=%CommonProgramFiles%\VST3\3Q.vst3"
echo Installing 3Q to "%DEST%" ...
if exist "%DEST%" rmdir /s /q "%DEST%"
xcopy "%~dp03Q.vst3" "%DEST%\" /E /I /Y /Q >nul
if %errorlevel% neq 0 (
  echo Something went wrong copying the plugin.
  pause
  exit /b 1
)

echo.
echo Done! In FL Studio: Options ^> Manage plugins ^> Find installed plugins.
pause
