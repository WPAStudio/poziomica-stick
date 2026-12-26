#!/usr/bin/env python3
"""Zamienia skompilowane moduly (.so) w venv na uniwersalne (x86_64 + arm64).

Potrzebne do zbudowania .app universal2 (Intel + Apple Silicon) na Macu z jednym typem procesora:
pip instaluje tylko wersje dla biezacej architektury, wiec dla kazdego "jednoarchitekturowego" .so
pobieramy kole (wheel) dla drugiej architektury i sklejamy oba pliki przez `lipo`.

Uzycie:  <venv>/bin/python tools/make_universal.py
"""
import glob
import importlib.metadata as md
import os
import subprocess
import sys
import sysconfig
import tempfile
import zipfile

SITE = sysconfig.get_paths()["purelib"]
PYVER = f"{sys.version_info.major}{sys.version_info.minor}"
OTHER = {"x86_64": ("arm64", "macosx_11_0_arm64"), "arm64": ("x86_64", "macosx_10_9_x86_64")}


def archs(path):
    out = subprocess.run(["lipo", "-archs", path], capture_output=True, text=True)
    return set(out.stdout.split())


def owner_map():
    """sciezka wzgledna pliku -> (nazwa pakietu, wersja)"""
    m = {}
    for dist in md.distributions():
        for f in dist.files or []:
            m[str(f).replace("\\", "/")] = (dist.metadata["Name"], dist.version)
    return m


def main():
    owners = owner_map()
    todo = {}
    for so in glob.glob(os.path.join(SITE, "**", "*.so"), recursive=True):
        rel = os.path.relpath(so, SITE).replace("\\", "/")
        if rel.startswith(("PyInstaller/", "_pyinstaller")):
            continue  # bootloader PyInstallera jest juz uniwersalny
        a = archs(so)
        if len(a) != 1:
            continue
        own = owners.get(rel)
        if not own:
            print(f"!! nie wiem, do jakiego pakietu nalezy {rel}")
            sys.exit(1)
        todo.setdefault(own, []).append((rel, a.pop()))

    if not todo:
        print("Wszystkie moduly sa juz uniwersalne.")
        return
    with tempfile.TemporaryDirectory() as tmp:
        for (name, ver), files in todo.items():
            have = files[0][1]
            want, plat = OTHER[have]
            dl = os.path.join(tmp, name)
            print(f"-> {name} {ver}: dociagam {want}")
            subprocess.run([sys.executable, "-m", "pip", "download", "-q", f"{name}=={ver}", "--no-deps",
                            "--only-binary=:all:", "--platform", plat, "--python-version", PYVER,
                            "--implementation", "cp", "-d", dl], check=True)
            whl = glob.glob(os.path.join(dl, "*.whl"))[0]
            with zipfile.ZipFile(whl) as z:
                for rel, _ in files:
                    other = os.path.join(tmp, "x_" + os.path.basename(rel))
                    with open(other, "wb") as f:
                        f.write(z.read(rel))
                    target = os.path.join(SITE, rel)
                    if have in archs(other):      # kolo juz uniwersalne
                        os.replace(other, target)
                    else:
                        subprocess.run(["lipo", "-create", target, other, "-output", target + ".u"], check=True)
                        os.replace(target + ".u", target)
                    print(f"   {rel}: {' + '.join(sorted(archs(target)))}")


if __name__ == "__main__":
    main()
