# Uchwyt Picatinny dla M5Stack StickS3 (anti-cant + timer)

Pliki:
* `sticks3_picatinny_mount.scad` – model parametryczny (OpenSCAD)
* `sticks3_mount_body.stl`, `sticks3_mount_jaw.stl` – gotowe do druku (domyślne ustawienia)

## Jak to działa
* StickS3 przykręcony od tyłu **2 śrubami M2** do otworów w obudowie (rozstaw 18 mm, 8,5 mm od końca z USB-C).
* Ekran do strzelca; boki, przód i USB-C całkowicie wolne (KEY1, KEY2, zasilanie, ładowanie).
* Zacisk siedzi płasko na górnej powierzchni szyny i dociska się na skosach 45° – urządzenie stoi
  dokładnie prostopadle do szyny, więc jest w poziomie razem z nią.
* Śruba M3 przechodzi przez rowek szyny, a obok jest bolec 5 mm w sąsiednim rowku – zero luzu wzdłuż szyny.
* Zacisk można założyć w dowolnym miejscu szyny (nie trzeba wsuwać od końca).

## Śruby
* 2× **M2×4** z łbem walcowym (DIN 912) lub półokrągłym (ISO 7380) – do Sticka
* 1× **M3×30** (DIN 912) + 1× nakrętka **M3**

Przed drukiem wkręć ręcznie śrubę M2 w otwór z tyłu Sticka i sprawdź gwint i głębokość (model zakłada ok. 2,5–3 mm).
M2×4 wchodzi ok. 2 mm – nie wkręcaj dłuższych na siłę.

## Druk
* Materiał: **PETG lub ASA** (PLA mięknie w słońcu na broni)
* Korpus: stroną przylegającą do Sticka na stole, bez podpór; szczęka: profilem na stole
* Warstwa 0,15–0,2 mm, 4–5 obrysów, wypełnienie 40–60%

## Montaż
1. Nakrętkę M3 wciśnij w sześciokątne gniazdo ruchomej szczęki.
2. Przykręć Sticka do płyty śrubami M2 (łby od strony lufy).
3. Wsuń śrubę M3 przez stałą szczękę, nałóż ruchomą szczękę, wkręć 2–3 obroty.
4. Połóż zacisk na szynie tak, by śruba weszła w jeden rowek, a bolec w sąsiedni; dokręć z wyczuciem.
5. W menu Sticka ustaw **Ekran: 180** (urządzenie stoi USB-C do góry), **Oś lufy: Z**, potem zrób **ZERO**.

## Parametry (góra pliku .scad)
| Parametr | Opis |
|---|---|
| `orientation` | `usb_up` (domyślnie), `usb_down`, `landscape_left`, `landscape_right` |
| `lift` | przerwa między zaciskiem a urządzeniem |
| `offset_x` | przesunięcie urządzenia w bok (np. żeby nie zasłaniało lunety) |
| `clr`, `v_clr` | luzy dopasowania do szyny (zmniejsz, jeśli za luźno) |
| `part` | `assembly` (podgląd), `body`, `jaw`, `print` |

Eksport STL: w OpenSCAD ustaw `part`, wciśnij F6, potem File → Export → STL.
Z terminala: `openscad -o body.stl -D 'part="body"' sticks3_picatinny_mount.scad`
