#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Pack local TMN3DS Data Builder or Xbox assets into TMNT/assets.zip."""

from pathlib import Path
from queue import Empty, Queue
import os
import shutil
import stat
import sys
import tempfile
from threading import Thread
from zipfile import ZIP_STORED, ZipFile, ZipInfo


# Classic single-disk ZIP; keep every offset representable by Xbox's signed
# 32-bit file APIs. Only the outer folder/file must satisfy FATX name lengths.
ZIP_SIZE_LIMIT = 0x7fffffff
ZIP_ENTRY_LIMIT = 16_384
ZIP_CENTRAL_LIMIT = 4 * 1024 * 1024
ZIP_PATH_LIMIT = 255
REQUIRED = (
    "menu/Frontend.txt",
    "menu/MainMenu.mnu",
    "menu/CharacterSelect.mnu",
    "menu/WorldMap.mnu",
    "stage/WorldMap.stg",
    "worldmap.txt",
)


def _is_reparse(info):
    return bool(getattr(info, "st_file_attributes", 0) &
                getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0x400))


def _directory(path):
    info = path.lstat()
    if not stat.S_ISDIR(info.st_mode) or _is_reparse(info):
        raise ValueError(f"Choose an ordinary folder, not a link: {path}")
    return path.resolve(strict=True)


def _archive_path(rel):
    name = rel.as_posix()
    if (not name.isascii() or len(name) > ZIP_PATH_LIMIT or
        any(not p or p in (".", "..") or p.endswith((".", " ")) or
            any(ord(c) < 32 or ord(c) == 127 or c in '<>:"\\|?*' for c in p)
            for p in rel.parts)):
        raise ValueError(f"Unsupported asset path: {name}")
    return name


def _asset_files(source):
    def raise_walk_error(error):
        raise error

    files, seen = [], set()
    total = 22  # end-of-central-directory record, with no archive comment
    central = 0
    for base, folders, names in os.walk(source, followlinks=False, onerror=raise_walk_error):
        here = Path(base)
        for leaf in sorted(folders + names):
            path = here / leaf
            name = _archive_path(path.relative_to(source))
            key = name.lower()
            if key in seen:
                raise ValueError(f"Two asset paths differ only by letter case: {name}")
            seen.add(key)

            info = path.lstat()
            if _is_reparse(info) or not (stat.S_ISDIR(info.st_mode) or stat.S_ISREG(info.st_mode)):
                raise ValueError(f"Links and special files cannot be installed: {name}")
            if stat.S_ISDIR(info.st_mode):
                continue

            files.append((name, path, info))
            # No ZIP64, extra fields, data descriptor, or file comments are
            # emitted by this writer. The name occurs in both headers.
            total += 30 + 46 + 2 * len(name) + info.st_size
            central += 46 + len(name)
            if (len(files) > ZIP_ENTRY_LIMIT or central > ZIP_CENTRAL_LIMIT or
                    total > ZIP_SIZE_LIMIT):
                raise ValueError("These assets are too large for this Xbox ZIP format.")

    available = {name.lower() for name, _, _ in files}
    missing = next((name for name in REQUIRED if name.lower() not in available), None)
    if missing:
        raise ValueError(f"Missing {missing}. Choose the data folder, not the PC game or its parent.")
    return sorted(files, key=lambda item: item[0].lower())


def _same_file(before, now):
    return (not _is_reparse(now) and stat.S_ISREG(now.st_mode) and
            (before.st_dev, before.st_ino, before.st_size, before.st_mtime_ns) ==
            (now.st_dev, now.st_ino, now.st_size, now.st_mtime_ns))


def _publish(temp, archive, replace):
    if replace:
        os.replace(temp, archive)
    elif os.name == "nt":
        # Windows rename is atomic on the same filesystem and fails if the
        # destination exists, including a file created after our early check.
        os.rename(temp, archive)
    else:
        # POSIX rename overwrites; hard-link the finished file exclusively,
        # then let cleanup remove the temporary name.
        os.link(temp, archive)


def install_assets(source, game, *, replace=False, progress=None):
    """Package bytes unchanged; publish only a complete, CRC-verified archive."""
    source = _directory(Path(source).expanduser())
    game = _directory(Path(game).expanduser())
    folder = game / "TMNT"
    if folder == source or folder in source.parents or source in folder.parents:
        raise ValueError("Choose a game folder whose TMNT folder is separate from the source.")

    archive = folder / "assets.zip"
    if folder.exists() or folder.is_symlink():
        _directory(folder)
    if archive.is_symlink():
        raise ValueError("Refusing to install over a link named assets.zip.")
    if archive.exists() and not replace:
        raise FileExistsError("TMNT/assets.zip already exists.")

    if progress:
        progress("Checking the asset folder…", 0, 0)
    files = _asset_files(source)
    created = False
    temp = None
    try:
        try:
            folder.mkdir()
            created = True
        except FileExistsError:
            _directory(folder)

        with tempfile.NamedTemporaryFile(dir=folder, prefix=".assets-", suffix=".tmp",
                                         delete=False) as pending:
            temp = Path(pending.name)
        with ZipFile(temp, "w", compression=ZIP_STORED, allowZip64=False) as out:
            for i, (name, path, expected) in enumerate(files, 1):
                entry = ZipInfo(name)
                entry.file_size = expected.st_size
                with path.open("rb") as inp:
                    if not _same_file(expected, os.fstat(inp.fileno())):
                        raise ValueError(f"Asset changed while packaging: {name}")
                    with out.open(entry, "w") as dst:
                        shutil.copyfileobj(inp, dst, length=1024 * 1024)
                    if not _same_file(expected, os.fstat(inp.fileno())):
                        raise ValueError(f"Asset changed while packaging: {name}")
                if progress and (i == len(files) or i % 16 == 1):
                    progress("Packing without compression…", i, len(files))

        if temp.stat().st_size > ZIP_SIZE_LIMIT:
            raise ValueError("The ZIP exceeds the Xbox size limit.")
        if progress:
            progress("Verifying the archive…", 0, 0)
        with ZipFile(temp) as check:
            if len(check.infolist()) != len(files):
                raise ValueError("The archive did not contain every asset.")
            bad = check.testzip()
            if bad is not None:
                raise ValueError(f"The archive failed verification: {bad}")
        with temp.open("rb+") as ready:
            os.fsync(ready.fileno())
        _publish(temp, archive, replace)
        return archive, len(files)
    finally:
        if temp is not None:
            temp.unlink(missing_ok=True)
        if created:
            try:
                folder.rmdir()  # Remove only an empty folder after failure.
            except OSError:
                pass


def launch():
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk

    root = tk.Tk()
    root.title("TMNT: Shredder’s Revenge Xbox Asset Installer")
    root.minsize(570, 280)
    panel = ttk.Frame(root, padding=18)
    panel.grid(sticky="nsew")
    root.columnconfigure(0, weight=1)
    root.rowconfigure(0, weight=1)
    panel.columnconfigure(0, weight=1)
    ttk.Label(panel, text="Prepare TMNT assets for an Original Xbox",
              font=("TkDefaultFont", 14, "bold")).grid(columnspan=2, sticky="w")
    ttk.Label(panel, wraplength=510,
              text="Choose your Data Builder output or an already-packed Xbox data folder. "
                   "Use the existing Xbox pack to preserve its texture settings. "
                   "This does not change your game or saves."
              ).grid(columnspan=2, row=1, sticky="ew", pady=(5, 12))

    source, game = tk.StringVar(), tk.StringVar()
    buttons, entries = [], []
    events = Queue()
    running = False

    def browse(variable, caption):
        path = filedialog.askdirectory(parent=root, title=caption, mustexist=True)
        if path:
            variable.set(path)

    for row, (label, field) in enumerate((
            ("Source data folder (contains menu and stage)", source),
            ("Xbox game folder (where default.xbe goes)", game))):
        index = 2 + row * 2
        ttk.Label(panel, text=label).grid(row=index, columnspan=2, sticky="w")
        entry = ttk.Entry(panel, textvariable=field)
        entry.grid(row=index + 1, column=0, sticky="ew", pady=(2, 9))
        button = ttk.Button(panel, text="Browse…",
                            command=lambda f=field, title=label: browse(f, title))
        button.grid(row=index + 1, column=1, padx=(8, 0), pady=(2, 9))
        buttons.append(button)
        entries.append(entry)

    status = tk.StringVar(value="Ready.")
    bar = ttk.Progressbar(panel, mode="determinate")
    bar.grid(row=7, columnspan=2, sticky="ew", pady=(0, 4))
    ttk.Label(panel, textvariable=status, wraplength=510).grid(
        row=8, columnspan=2, sticky="w")

    def set_busy(value):
        nonlocal running
        running = value
        for widget in [*buttons, *entries]:
            widget.configure(state="disabled" if value else "normal")

    def poll():
        while True:
            try:
                tag, data = events.get_nowait()
            except Empty:
                break
            if tag == "progress":
                message, completed, count = data
                status.set(message)
                if count:
                    bar.stop()
                    bar.configure(mode="determinate", maximum=count, value=completed)
                elif bar.cget("mode") != "indeterminate":
                    bar.configure(mode="indeterminate")
                    bar.start(15)
            else:
                set_busy(False)
                bar.stop()
                bar.configure(mode="determinate", maximum=100, value=100 if tag == "done" else 0)
                if tag == "done":
                    path, count = data
                    status.set(f"Verified {count:,} assets.")
                    messagebox.showinfo("Assets ready",
                                        f"Created:\n{path}\n\nTransfer the ZIP as-is. Do not extract it on the Xbox.",
                                        parent=root)
                else:
                    status.set("No new archive was installed.")
                    messagebox.showerror("Could not install assets", data, parent=root)
        if running:
            root.after(50, poll)

    def start():
        src, dest = source.get().strip(), game.get().strip()
        if not src or not dest:
            messagebox.showerror("Choose both folders",
                                 "Select a source data folder and an Xbox game folder.", parent=root)
            return
        previous = Path(dest).expanduser() / "TMNT" / "assets.zip"
        replace = previous.is_file() and not previous.is_symlink()
        if replace and not messagebox.askyesno(
                "Replace the existing archive?",
                f"{previous}\n\nReplace it after the new archive has been verified?",
                default="no", parent=root):
            return
        set_busy(True)
        status.set("Checking the asset folder…")

        def worker():
            try:
                result = install_assets(src, dest, replace=replace,
                                        progress=lambda *a: events.put(("progress", a)))
                events.put(("done", result))
            except Exception as error:
                events.put(("error", str(error)))

        Thread(target=worker).start()
        root.after(50, poll)

    install = ttk.Button(panel, text="Create Xbox Asset ZIP", command=start)
    install.grid(row=6, columnspan=2, sticky="e", pady=(2, 9))
    buttons.append(install)
    entries[0].focus_set()
    root.protocol("WM_DELETE_WINDOW", lambda: None if running else root.destroy())
    root.mainloop()


if __name__ == "__main__":
    try:
        launch()
    except ImportError:
        print("The installer needs Python 3.10 or later with Tcl/Tk.", file=sys.stderr)
        sys.exit(2)
