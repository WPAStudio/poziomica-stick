@echo off
rem Buduje "Wgrywarka Poziomicy.exe" (jeden plik, nie wymaga Pythona u odbiorcy).
rem Uruchom na dowolnym komputerze z Windows i Pythonem 3 (python.org). Wynik: dist\Wgrywarka Poziomicy.exe
setlocal
cd /d "%~dp0.."
if not exist firmware\sticktimer-app.bin ( echo Brak firmware\sticktimer-app.bin & pause & exit /b 1 )
if not exist firmware\sticktimer-factory.bin ( echo Brak firmware\sticktimer-factory.bin & pause & exit /b 1 )
set PY=
where py >nul 2>nul && set PY=py -3
if not defined PY ( where python >nul 2>nul && set PY=python )
if not defined PY ( echo Nie znaleziono Pythona 3 - zainstaluj z python.org & pause & exit /b 1 )
%PY% -m venv build\venv-exe || ( pause & exit /b 1 )
build\venv-exe\Scripts\python.exe -m pip install -q --upgrade pip
build\venv-exe\Scripts\python.exe -m pip install -q "esptool>=4.7,<6" "pyinstaller>=6" || ( pause & exit /b 1 )
build\venv-exe\Scripts\pyinstaller.exe --noconfirm --clean --onefile --windowed --name "Wgrywarka Poziomicy" --collect-all esptool --add-data "%CD%\firmware;firmware" --distpath "%CD%\dist" --workpath "%CD%\build\pyi" --specpath "%CD%\build" "%CD%\tools\wgrywarka.py" || ( pause & exit /b 1 )
echo.
echo Gotowe: dist\Wgrywarka Poziomicy.exe
pause
