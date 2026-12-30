@echo off
rem Runaway Builder: everything stays in this folder. Downloads the embeddable Python the first time (curl.exe and tar.exe are part of Windows 10/11).
setlocal
cd /d "%~dp0"
set "PYDIR=%~dp0runtime\python-3.11.9"
if not exist "%PYDIR%\python.exe" (
  echo Premier lancement: telechargement de Python dans le dossier de l'appli...
  mkdir "%~dp0runtime\_downloads" 2>nul
  "%SystemRoot%\System32\curl.exe" -L -o "%~dp0runtime\_downloads\python-embed.zip" https://www.python.org/ftp/python/3.11.9/python-3.11.9-embed-amd64.zip || goto :err
  mkdir "%PYDIR%" 2>nul
  "%SystemRoot%\System32\tar.exe" -xf "%~dp0runtime\_downloads\python-embed.zip" -C "%PYDIR%" || goto :err
)
set "USERPROFILE=%~dp0home"
set "APPDATA=%~dp0home\AppData\Roaming"
set "LOCALAPPDATA=%~dp0home\AppData\Local"
set "TEMP=%~dp0home\Temp"
set "TMP=%~dp0home\Temp"
mkdir "%TEMP%" 2>nul
"%PYDIR%\python.exe" -I "%~dp0app\server.py" %*
goto :eof
:err
echo Echec du telechargement. Verifiez la connexion Internet.
pause
