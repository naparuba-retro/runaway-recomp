@echo off
rem Essai du tactile sous Windows : la souris joue le doigt. Bouton gauche enfonce = doigt pose.
cd /d "%~dp0"
set RUNAWAY_TOUCH=2
set __COMPAT_LAYER=RunAsInvoker
start "" essai_portage.exe
