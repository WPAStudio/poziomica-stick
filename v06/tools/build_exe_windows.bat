@echo off
rem Buduje "Wgrywarka Poziomicy.exe" (jeden plik, nie wymaga Pythona u odbiorcy).
rem Uruchom na dowolnym komputerze z Windows i Pythonem 3 (python.org). Wynik: dist\Wgrywarka Poziomicy.exe
setlocal
cd /d "%~dp0.."
if not exist firmware\sticktimer-app.bin ( echo Brak firmware\sticktimer-app.bin & call :koniec & exit /b 1 )
if not exist firmware\sticktimer-factory.bin ( echo Brak firmware\sticktimer-factory.bin & call :koniec & exit /b 1 )
set PY=
where py >nul 2>nul && set PY=py -3
if not defined PY ( where python >nul 2>nul && set PY=python )
if not defined PY ( echo Nie znaleziono Pythona 3 - zainstaluj z python.org & call :koniec & exit /b 1 )
%PY% -m venv build\venv-exe || ( call :koniec & exit /b 1 )
build\venv-exe\Scripts\python.exe -m pip install -q --upgrade pip
build\venv-exe\Scripts\python.exe -m pip install -q "esptool==5.6.0" "pyinstaller>=6" || ( call :koniec & exit /b 1 )
rem Lekka wersja: bez bibliotek, ktorych samo wgrywanie nie uzywa
set BEZ=
for %%M in (cryptography cffi reedsolo bitstring bitarray espefuse espsecure yaml pygments PIL numpy setuptools pkg_resources unittest pydoc) do call set BEZ=%%BEZ%% --exclude-module %%M
build\venv-exe\Scripts\pyinstaller.exe --noconfirm --clean --onefile --windowed --name "Wgrywarka Poziomicy" --collect-all esptool %BEZ% --add-data "%CD%\firmware;firmware" --distpath "%CD%\dist" --workpath "%CD%\build\pyi" --specpath "%CD%\build" "%CD%\tools\wgrywarka.py" || ( call :koniec & exit /b 1 )
echo.
echo Gotowe: dist\Wgrywarka Poziomicy.exe
call :koniec
exit /b 0

:koniec
if not defined CI pause
exit /b 0
