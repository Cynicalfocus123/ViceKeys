@echo off
title ViceKeys
if not exist "%~dp0files\installer.ps1" (
  echo Right-click ViceKeys.zip, choose "Extract All", and run Install.bat from the new folder.
  pause
  exit /b 1
)
echo.
echo   ViceKeys installer
echo   ------------------
echo   The ViceKeys window opens in a few seconds.
echo   Please keep this black window open until you are done.
echo.
powershell -NoProfile -STA -ExecutionPolicy Bypass -File "%~dp0files\installer.ps1" %*
if errorlevel 1 pause
