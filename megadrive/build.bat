@echo off
rem build.bat : compile -> mdt5.bin     build.bat data : regenere aussi graphismes et musique
setlocal
cd /d "%~dp0"
if not defined GDK set GDK=%USERPROFILE%\Touhou5\tools\sgdk
set GDK=%GDK:\=/%
if not "%1"=="data" goto build
python gen\th05.py || exit /b 1
python gen\entree.py || exit /b 1
python gen\oeil.py || exit /b 1
python gen\bilan.py || exit /b 1
python gen\generique.py || exit /b 1
python gen\end.py || exit /b 1
python gen\lang.py || exit /b 1
python gen\overlay.py || exit /b 1
python gen\bombs.py || exit /b 1
python gen\title.py || exit /b 1
python gen\hi.py
python gen\shots.py || exit /b 1
python gen\demos.py || exit /b 1
python gen\music.py || exit /b 1
:build
"%GDK%/bin/make.exe" -f "%GDK%/makefile.gen" -j8 release
if errorlevel 1 exit /b 1
copy /y out\rom.bin mdt5.bin >nul
