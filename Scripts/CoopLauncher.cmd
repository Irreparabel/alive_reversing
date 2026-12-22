@echo off
rem Startet den Koop-Launcher ohne Konsolenfenster.
start "" powershell -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File "%~dp0CoopLauncher.ps1"
