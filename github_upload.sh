#!/bin/bash
# Wgrywa projekt na GitHub:  logowanie -> wyslanie kodu -> Release v06 -> wylogowanie.
# Istniejacego repozytorium nie zmienia (publiczne zostaje publiczne). Gdy go nie ma, tworzy prywatne.
# Uzycie (w Terminalu, w tym folderze):   ./github_upload.sh            (repozytorium: poziomica-stick)
#                                          ./github_upload.sh inna-nazwa
set -euo pipefail
cd "$(dirname "$0")"
REPO="${1:-poziomica-stick}"
TAG="v06"
step() { printf '\n\033[1;36m== %s ==\033[0m\n' "$1"; }

command -v gh >/dev/null || { echo "Brak GitHub CLI. Zainstaluj:  brew install gh"; exit 1; }
[ -d .git ] || { echo "Ten folder nie jest repozytorium git."; exit 1; }
if [ -n "$(git status --porcelain)" ]; then
  echo "Są niezapisane zmiany. Najpierw zapisz je:"
  echo "  git add -A && git commit -m \"Opis zmian\""
  exit 1
fi

# Pliki wydania. Sprawdzane przed logowaniem, zeby nie opublikowac wgrywarki ze starym firmware.
APP="$TAG/firmware/sticktimer-app.bin"; FACTORY="$TAG/firmware/sticktimer-factory.bin"
MAC="$TAG/dist/Wgrywarka-Poziomicy-mac.zip"; WIN="$TAG/dist/Wgrywarka-Poziomicy-windows.exe"
NOTES="docs/release-$TAG.md"
for f in "$APP" "$FACTORY" "$NOTES"; do [ -f "$f" ] || { echo "Brak pliku $f"; exit 1; }; done
ASSETS=("$APP" "$FACTORY")
if [ -f "$MAC" ]; then
  for f in "$APP" "$FACTORY"; do
    unzip -p "$MAC" "*/Resources/firmware/$(basename "$f")" | cmp -s - "$f" || {
      echo "Wgrywarka dla Maca ma inny firmware niż $f. Zbuduj ją ponownie:"
      echo "  bash $TAG/tools/build_app_mac.sh"
      exit 1
    }
  done
  ASSETS+=("$MAC")
else
  echo "Uwaga: brak $MAC – na GitHubie zostanie dotychczasowa wgrywarka dla Maca."
fi
if [ ! -f "$WIN" ]; then
  echo "Uwaga: brak $WIN – na GitHubie zostanie dotychczasowa wgrywarka dla Windows."
elif [ "$APP" -nt "$WIN" ] || [ "$FACTORY" -nt "$WIN" ]; then
  echo "Wgrywarka dla Windows jest starsza niż firmware. Zbuduj ją na GitHubie (Actions → Wgrywarka Windows)"
  echo "i zapisz jako $WIN albo usuń ten plik, żeby go pominąć."
  exit 1
else
  ASSETS+=("$WIN")
fi

step "1/4 Logowanie do GitHub (otworzy się przeglądarka)"
gh auth login --hostname github.com --git-protocol https --web --clipboard
logout() { step "4/4 Wylogowanie"; gh auth logout --hostname github.com || true; }
trap logout EXIT                      # wylogowanie także po błędzie
GHUSER="$(gh api user --jq .login)"
echo "Zalogowano jako: $GHUSER"

step "2/4 Repozytorium $GHUSER/$REPO i wysłanie kodu"
if gh repo view "$GHUSER/$REPO" >/dev/null 2>&1; then
  echo "Repozytorium już istnieje – wysyłam zmiany."
else
  gh repo create "$REPO" --private --description "Anti-cant (poziomica) + mówiący timer dla M5Stack StickS3"
fi
git remote remove origin 2>/dev/null || true
git remote add origin "https://github.com/$GHUSER/$REPO.git"
# dane logowania tylko na czas tego polecenia (nic nie zostaje w konfiguracji git)
git -c credential.helper= -c 'credential.helper=!gh auth git-credential' push -u origin HEAD:main

step "3/4 Release $TAG (wgrywarka + firmware do pobrania)"
if gh release view "$TAG" -R "$GHUSER/$REPO" >/dev/null 2>&1; then
  gh release upload "$TAG" "${ASSETS[@]}" -R "$GHUSER/$REPO" --clobber
else
  gh release create "$TAG" "${ASSETS[@]}" -R "$GHUSER/$REPO" --target main \
    --title "Poziomica $TAG" --notes-file "$NOTES"
fi
echo
echo "Gotowe:  https://github.com/$GHUSER/$REPO"
echo "Pobieranie:  https://github.com/$GHUSER/$REPO/releases/tag/$TAG"
