#!/bin/bash
# Wgrywa projekt na GitHub:  logowanie -> prywatne repozytorium -> wyslanie kodu -> Release v04 -> wylogowanie.
# Uzycie (w Terminalu, w tym folderze):   ./github_upload.sh            (repozytorium: poziomica-stick)
#                                          ./github_upload.sh inna-nazwa
set -euo pipefail
cd "$(dirname "$0")"
REPO="${1:-poziomica-stick}"
TAG="v04"
step() { printf '\n\033[1;36m== %s ==\033[0m\n' "$1"; }

command -v gh >/dev/null || { echo "Brak GitHub CLI. Zainstaluj:  brew install gh"; exit 1; }
[ -d .git ] || { echo "Ten folder nie jest repozytorium git."; exit 1; }
if [ -n "$(git status --porcelain)" ]; then
  echo "Są niezapisane zmiany. Najpierw zapisz je:"
  echo "  git add -A && git commit -m \"Opis zmian\""
  exit 1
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
ASSETS=(v04/firmware/sticktimer-app.bin v04/firmware/sticktimer-factory.bin)
[ -f v04/dist/Wgrywarka-Poziomicy-mac.zip ] && ASSETS+=(v04/dist/Wgrywarka-Poziomicy-mac.zip)
[ -f "v04/dist/Wgrywarka Poziomicy.exe" ] && ASSETS+=("v04/dist/Wgrywarka Poziomicy.exe")
if gh release view "$TAG" -R "$GHUSER/$REPO" >/dev/null 2>&1; then
  gh release upload "$TAG" "${ASSETS[@]}" -R "$GHUSER/$REPO" --clobber
else
  gh release create "$TAG" "${ASSETS[@]}" -R "$GHUSER/$REPO" --target main \
    --title "Poziomica v04" --notes-file docs/release-v04.md
fi
echo
echo "Gotowe:  https://github.com/$GHUSER/$REPO"
echo "Pobieranie:  https://github.com/$GHUSER/$REPO/releases/tag/$TAG"
