@echo off
rem What recomplauncher.json runs: "prepare" builds the games, "play" starts one. See app\rl.py.
setlocal
set "PYDIR=%~dp0runtime\python-3.11.9"
if exist "%PYDIR%\python.exe" goto run
echo progress 0.00 Telechargement de Python
mkdir "%~dp0runtime\_downloads" 2>nul
"%SystemRoot%\System32\curl.exe" -sSfL -o "%~dp0runtime\_downloads\python-embed.zip" https://www.python.org/ftp/python/3.11.9/python-3.11.9-embed-amd64.zip || goto err
mkdir "%PYDIR%" 2>nul
"%SystemRoot%\System32\tar.exe" -xf "%~dp0runtime\_downloads\python-embed.zip" -C "%PYDIR%" || goto err
:run
"%PYDIR%\python.exe" -I "%~dp0app\rl.py" %*
exit /b %errorlevel%
:err
echo Echec du telechargement de Python. Verifiez la connexion Internet.
exit /b 1
