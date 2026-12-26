#!/usr/bin/env python3
"""Wgrywarka firmware dla poziomicy StickS3 (Windows / macOS).

Obsluga: wybierz firmware -> podlacz urzadzenie -> Wgraj.
  - port wykrywany sam (USB Espressif),
  - adres wgrania ustalany z pliku (pelny obraz -> 0x0, aplikacja -> 0x10000),
  - urzadzenie przechodzi w tryb wgrywania samo (USB), w razie bledu podpowiedz z przyciskiem.

Uruchamianie bez instalacji Pythona: spakowana wersja .exe / .app (tools/build_*).
Recznie:  python3 tools/wgrywarka.py   (wymaga: pip install esptool)
"""
import glob
import os
import queue
import re
import sys
import threading
import tkinter as tk
from tkinter import filedialog, ttk

try:
    import esptool
    from serial.tools import list_ports
except ImportError:
    print("Brak modulu esptool. Zainstaluj:  pip install esptool")
    sys.exit(1)

HERE = os.path.dirname(os.path.abspath(__file__))
ESPRESSIF_VID = 0x303A
ESP32S3_CHIP_ID = 9
BAUD = "921600"
ESPTOOL_V5 = int(getattr(esptool, "__version__", "4").split(".")[0]) >= 5
CMD_WRITE = "write-flash" if ESPTOOL_V5 else "write_flash"

# przyjazne nazwy znanych plikow
KNOWN = {
    "sticktimer-app.bin": "Poziomica v06 – aktualizacja",
    "sticktimer-factory.bin": "Poziomica v06 – pełna instalacja",
}
OTHER = "Inny plik…"


def firmware_dirs():
    """Foldery z firmware: obok programu (mozna dokladac pliki) i wbudowany w program."""
    dirs = []
    if getattr(sys, "frozen", False):
        exe_dir = os.path.dirname(sys.executable)
        dirs.append(os.path.join(exe_dir, "firmware"))
        if sys.platform == "darwin":  # X.app/Contents/MacOS -> folder obok X.app
            dirs.append(os.path.normpath(os.path.join(exe_dir, "..", "..", "..", "firmware")))
        dirs.append(os.path.join(getattr(sys, "_MEIPASS", exe_dir), "firmware"))
    else:
        dirs.append(os.path.normpath(os.path.join(HERE, "..", "firmware")))
    return [d for d in dirs if os.path.isdir(d)]


def list_firmware():
    """[(etykieta, sciezka)] - pierwszy wpis to domyslny wybor."""
    seen, out = set(), []
    for d in firmware_dirs():
        for p in sorted(glob.glob(os.path.join(d, "*.bin"))):
            name = os.path.basename(p)
            if name in seen:
                continue
            seen.add(name)
            out.append((KNOWN.get(name, name), p))
    order = list(KNOWN)
    out.sort(key=lambda e: (order.index(os.path.basename(e[1])) if os.path.basename(e[1]) in order else 99, e[0]))
    return out


def inspect_image(path):
    """Zwraca (adres, pelny_obraz, blad). Sprawdza naglowek obrazu ESP32-S3."""
    try:
        with open(path, "rb") as f:
            data = f.read(0x8000 + 2)
            size = os.path.getsize(path)
    except OSError as e:
        return None, False, f"Nie można odczytać pliku: {e}"
    if size < 0x100 or data[0] != 0xE9:
        return None, False, "To nie jest plik firmware ESP32."
    chip = data[12] | (data[13] << 8)
    if chip != ESP32S3_CHIP_ID:
        return None, False, "Ten plik jest dla innego układu niż ESP32-S3 (StickS3)."
    full = len(data) >= 0x8002 and data[0x8000:0x8002] == b"\xAA\x50"   # tablica partycji -> pelny obraz
    return ("0x0" if full else "0x10000"), full, None


def find_device():
    """Pierwszy port USB Espressif (StickS3) albo None."""
    for p in sorted(list_ports.comports(), key=lambda p: p.device):
        if p.vid == ESPRESSIF_VID and not (sys.platform == "darwin" and p.device.startswith("/dev/tty.")):
            return p.device
    return None


class QueueWriter:
    def __init__(self, q):
        self.q = q

    def write(self, s):
        if s:
            self.q.put(("log", s))

    def flush(self):
        pass


class App:
    def __init__(self, root):
        self.root = root
        self.q = queue.Queue()
        self.busy = False
        self.port = None
        self.fw_path = None
        root.title("Wgrywarka poziomicy StickS3")
        root.minsize(520, 330)
        root.resizable(True, False)

        frm = ttk.Frame(root, padding=16)
        frm.pack(fill="both", expand=True)
        big = ("TkDefaultFont", 13, "bold")

        # 1. firmware
        ttk.Label(frm, text="1. Firmware", font=big).pack(anchor="w")
        row = ttk.Frame(frm)
        row.pack(fill="x", pady=(4, 0))
        self.fw_list = list_firmware()
        self.fw_var = tk.StringVar()
        self.fw_box = ttk.Combobox(row, textvariable=self.fw_var, state="readonly",
                                   values=[l for l, _ in self.fw_list] + [OTHER])
        self.fw_box.pack(side="left", fill="x", expand=True)
        self.fw_box.bind("<<ComboboxSelected>>", self.on_fw_selected)
        self.fw_note = ttk.Label(frm, text="", foreground="#666")
        self.fw_note.pack(anchor="w", pady=(2, 12))

        # 2. urzadzenie
        ttk.Label(frm, text="2. Urządzenie", font=big).pack(anchor="w")
        self.dev_label = ttk.Label(frm, text="")
        self.dev_label.pack(anchor="w", pady=(4, 12))

        # 3. wgraj
        self.flash_btn = ttk.Button(frm, text="Wgraj", command=self.start)
        self.flash_btn.pack(fill="x", ipady=8)
        self.progress = ttk.Progressbar(frm, mode="determinate", maximum=100)
        self.progress.pack(fill="x", pady=(10, 4))
        self.status = ttk.Label(frm, text="", wraplength=480, justify="left")
        self.status.pack(anchor="w")

        # szczegoly (log) - zwiniete
        self.log_shown = False
        self.log_btn = ttk.Button(frm, text="Pokaż szczegóły", command=self.toggle_log)
        self.log_btn.pack(anchor="e", pady=(8, 0))
        self.log = tk.Text(frm, height=12, wrap="word", font=("Courier", 10))

        if self.fw_list:
            self.select_fw(0)
        else:
            self.fw_note.config(text="Brak wbudowanego firmware – wybierz „Inny plik…”.")
        self.update_device()
        root.after(100, self.poll)

    # ---------------------------------------------------------------
    def toggle_log(self):
        if self.log_shown:
            self.log.pack_forget(); self.log_btn.config(text="Pokaż szczegóły")
            self.root.resizable(True, False)
        else:
            self.root.resizable(True, True)
            self.log.pack(fill="both", expand=True, pady=(6, 0)); self.log_btn.config(text="Ukryj szczegóły")
        self.log_shown = not self.log_shown

    def append(self, text):
        self.log.insert("end", text)
        self.log.see("end")

    def select_fw(self, idx):
        label, path = self.fw_list[idx]
        self.fw_box.current(idx)
        self.set_fw(path)

    def on_fw_selected(self, _e=None):
        if self.fw_var.get() == OTHER:
            start = firmware_dirs()[0] if firmware_dirs() else os.path.expanduser("~")
            path = filedialog.askopenfilename(title="Wybierz plik firmware", initialdir=start,
                                              filetypes=[("Firmware", "*.bin"), ("Wszystkie pliki", "*.*")])
            if not path:  # anulowano -> wracamy do poprzedniego
                if self.fw_path:
                    self.fw_var.set(next((l for l, p in self.fw_list if p == self.fw_path),
                                         os.path.basename(self.fw_path)))
                return
            self.fw_list.append((os.path.basename(path), path))
            self.fw_box["values"] = [l for l, _ in self.fw_list] + [OTHER]
            self.select_fw(len(self.fw_list) - 1)
            return
        idx = self.fw_box.current()
        if 0 <= idx < len(self.fw_list):
            self.set_fw(self.fw_list[idx][1])

    def set_fw(self, path):
        addr, full, err = inspect_image(path)
        if err:
            self.fw_path = None
            self.fw_note.config(text=err, foreground="#c00")
        else:
            self.fw_path = path
            if full:
                self.fw_note.config(text="Pełna instalacja: kasuje ustawienia i ZERO poziomicy.", foreground="#b36b00")
            else:
                self.fw_note.config(text="Aktualizacja: ustawienia i ZERO zostają.", foreground="#2a7a2a")
        self.refresh_button()

    def update_device(self):
        if not self.busy:
            port = find_device()
            if port != self.port:
                self.port = port
                if port:
                    self.dev_label.config(text=f"●  Podłączone  ({port})", foreground="#2a7a2a")
                else:
                    self.dev_label.config(text="○  Podłącz StickS3 kablem USB-C", foreground="#888")
                self.refresh_button()
        self.root.after(1000, self.update_device)

    def refresh_button(self):
        ready = bool(self.port and self.fw_path and not self.busy)
        self.flash_btn.config(state="normal" if ready else "disabled")
        if not self.busy and not self.status.cget("text").startswith(("Gotowe", "Nie udało")):
            self.status.config(text="Można wgrywać." if ready else "")

    # ---------------------------------------------------------------
    def start(self):
        if self.busy or not self.port or not self.fw_path:
            return
        addr, _, err = inspect_image(self.fw_path)
        if err:
            self.status.config(text=err)
            return
        args = ["--chip", "esp32s3", "--port", self.port, "--baud", BAUD, CMD_WRITE, addr, self.fw_path]
        self.busy = True
        self.flash_btn.config(state="disabled")
        self.fw_box.config(state="disabled")
        self.progress["value"] = 0
        self.log.delete("1.0", "end")
        self.append(f"esptool {' '.join(args)}\n\n")
        self.status.config(text="Wgrywanie… nie odłączaj kabla.", foreground="")
        threading.Thread(target=self.worker, args=(args,), daemon=True).start()

    def worker(self, args):
        old_out, old_err = sys.stdout, sys.stderr
        sys.stdout = sys.stderr = QueueWriter(self.q)
        ok, err = False, ""
        try:
            esptool.main(args)
            ok = True
        except SystemExit as e:
            ok = e.code in (0, None)
            if not ok:
                err = f"esptool zakończył się kodem {e.code}"
        except Exception as e:  # FatalError, SerialException itd.
            err = str(e)
        finally:
            sys.stdout, sys.stderr = old_out, old_err
        self.q.put(("done", (ok, err)))

    def poll(self):
        try:
            while True:
                kind, data = self.q.get_nowait()
                if kind == "log":
                    for m in re.finditer(r"\((\d+)\s*%\)", data):
                        self.progress["value"] = int(m.group(1))
                    self.append(data.replace("\r", "\n"))
                else:
                    self.finish(*data)
        except queue.Empty:
            pass
        self.root.after(100, self.poll)

    def finish(self, ok, err):
        self.busy = False
        self.fw_box.config(state="readonly")
        if ok:
            self.progress["value"] = 100
            self.status.config(text="Gotowe! Urządzenie uruchomi się samo. Jeśli ekran jest wygaszony, "
                                    "kliknij raz przycisk zasilania.", foreground="#2a7a2a")
        else:
            self.progress["value"] = 0
            self.append(f"\nBŁĄD: {err}\n")
            self.status.config(text="Nie udało się. Przytrzymaj przycisk zasilania na StickS3, aż zamiga "
                                    "zielona dioda, puść go i kliknij Wgraj jeszcze raz.", foreground="#c00")
        self.port = None          # wymus ponowne wykrycie portu (po resecie moze sie zmienic)
        self.refresh_button()


def selftest():
    """Test bez okna: python wgrywarka.py --selftest [plik]. Plik jest potrzebny dla .exe, ktory nie ma konsoli."""
    i = sys.argv.index("--selftest") + 1
    if i < len(sys.argv):
        sys.stdout = sys.stderr = open(sys.argv[i], "w", encoding="utf-8", buffering=1)
    try:
        run_selftest()
    except BaseException:
        import traceback
        traceback.print_exc()
        sys.exit(1)


def run_selftest():
    print("esptool", getattr(esptool, "__version__", "?"), "| komenda:", CMD_WRITE)
    print("foldery firmware:", firmware_dirs())
    for label, path in list_firmware():
        print(" ", label, "->", os.path.basename(path), inspect_image(path))
        if inspect_image(path)[2]:
            raise RuntimeError("zly plik firmware")
        try:                                  # esptool z tymi samymi bibliotekami co przy wgrywaniu
            esptool.main(["--chip", "esp32s3", "image-info" if ESPTOOL_V5 else "image_info", path])
        except SystemExit as e:
            if e.code:
                raise
    if len(list_firmware()) < 2:
        raise RuntimeError("brak wbudowanego firmware")
    print("urzadzenie:", find_device())
    root = tk.Tk(); root.destroy()
    print("tkinter OK")
    print("SELFTEST OK")


def main():
    if "--selftest" in sys.argv:
        selftest()
        return
    root = tk.Tk()
    try:
        ttk.Style().theme_use("aqua" if sys.platform == "darwin" else "vista")
    except tk.TclError:
        pass
    App(root)
    root.mainloop()


if __name__ == "__main__":
    main()
