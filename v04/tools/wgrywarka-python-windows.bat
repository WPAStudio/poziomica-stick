@echo off
rem Wgrywarka firmware poziomicy StickS3 - Windows. Kliknij dwukrotnie.
cd /d "%~dp0.."
set VENV=tools\.venv
set PY=
where py >nul 2>nul && set PY=py -3
if not defined PY ( where python >nul 2>nul && set PY=python )
if not defined PY (
  echo Nie znaleziono Pythona 3.
  echo Zainstaluj go ze strony https://www.python.org/downloads/
  echo i przy instalacji zaznacz "Add python.exe to PATH".
  pause & exit /b 1
)
if not exist "%VENV%\Scripts\python.exe" (
  echo Pierwsze uruchomienie: instaluje esptool, wymaga internetu...
  %PY% -m venv "%VENV%" || ( pause & exit /b 1 )
)
"%VENV%\Scripts\python.exe" -c "import esptool" >nul 2>nul || "%VENV%\Scripts\python.exe" -m pip install -q "esptool>=4.7,<6" || ( echo Blad instalacji esptool. & pause & exit /b 1 )
start "" "%VENV%\Scripts\pythonw.exe" tools\wgrywarka.py
