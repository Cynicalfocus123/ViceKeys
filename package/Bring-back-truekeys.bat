@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\bring-back-truekeys.ps1" %*
pause
