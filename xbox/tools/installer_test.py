#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Synthetic assets only; verify the installer and optional real Tk workflow."""

from pathlib import Path, PurePosixPath
from tempfile import TemporaryDirectory
from unittest import TestCase, main, mock, skipUnless
from zipfile import ZIP_STORED, ZipFile
import os
import struct

import installer


def _fixture(source):
    content = {name: b"asset\x00" + name.encode() for name in installer.REQUIRED}
    content["audio/a-long-music-name-that-does-not-fit-fatx-as-a-loose-file.mus"] = bytes(range(256))
    content["optional/mixed/zero.bin"] = b""
    for name, data in content.items():
        path = source / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    return content


class InstallerTests(TestCase):
    def setUp(self):
        self.tmp = TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name).resolve()
        self.source = self.root / "TMN3DS"
        self.content = _fixture(self.source)
        self.game = self.root / "Game"
        self.game.mkdir()
        (self.game / "default.xbe").write_bytes(b"leave this alone")
        self.dest = self.game / "TMNT/assets.zip"

    def test_stored_members_and_no_changes_to_source_or_executable(self):
        events = []
        self.assertEqual(installer.install_assets(self.source, self.game,
                                                  progress=lambda *a: events.append(a)),
                         (self.dest, len(self.content)))
        with ZipFile(self.dest) as archive:
            self.assertIsNone(archive.testzip())
            self.assertEqual(set(archive.namelist()), set(self.content))
            for info in archive.infolist():
                self.assertEqual(info.compress_type, ZIP_STORED)
                self.assertEqual(info.flag_bits, 0)
                self.assertEqual(info.extra, b"")
                self.assertEqual(info.file_size, info.compress_size)
                self.assertEqual(archive.read(info), self.content[info.filename])
                with self.dest.open("rb") as stream:
                    stream.seek(info.header_offset)
                    head = stream.read(30)
                    fields = struct.unpack("<I5H3I2H", head)
                    self.assertEqual(fields[0], 0x04034b50)
                    self.assertEqual(fields[2:4], (0, ZIP_STORED))
                    self.assertEqual(fields[-1], 0)
                    self.assertEqual(stream.read(fields[-2]).decode("ascii"), info.filename)
        self.assertIn("Verifying", events[-1][0])
        self.assertEqual(list((self.game / "TMNT").iterdir()), [self.dest])
        self.assertEqual((self.game / "default.xbe").read_bytes(), b"leave this alone")
        for name, data in self.content.items():
            self.assertEqual((self.source / name).read_bytes(), data)

    def test_requires_explicit_replace_and_preserves_old_zip_on_failure(self):
        installer.install_assets(self.source, self.game)
        old = self.dest.read_bytes()
        with self.assertRaises(FileExistsError):
            installer.install_assets(self.source, self.game)
        with mock.patch.object(installer.ZipFile, "testzip", return_value="menu/Frontend.txt"):
            with self.assertRaisesRegex(ValueError, "failed verification"):
                installer.install_assets(self.source, self.game, replace=True)
        self.assertEqual(self.dest.read_bytes(), old)
        self.assertEqual(list((self.game / "TMNT").iterdir()), [self.dest])
        (self.source / "worldmap.txt").write_bytes(b"changed")
        installer.install_assets(self.source, self.game, replace=True)
        with ZipFile(self.dest) as archive:
            self.assertEqual(archive.read("worldmap.txt"), b"changed")

    def test_no_overwrite_when_other_process_places_target_late(self):
        publish = installer._publish

        def competing_writer(temp, archive, replace):
            archive.write_bytes(b"preexisting")
            return publish(temp, archive, replace)

        with mock.patch.object(installer, "_publish", side_effect=competing_writer):
            with self.assertRaises(FileExistsError):
                installer.install_assets(self.source, self.game)
        self.assertEqual(self.dest.read_bytes(), b"preexisting")
        self.assertEqual(list((self.game / "TMNT").iterdir()), [self.dest])

    def test_wrong_source_and_oversize_leave_no_output(self):
        unrelated = self.root / "NotTheGame"
        unrelated.mkdir()
        with self.assertRaisesRegex(ValueError, "Missing menu/"):
            installer.install_assets(unrelated, self.game)
        for limit, value in (("ZIP_SIZE_LIMIT", 120), ("ZIP_ENTRY_LIMIT", 3),
                             ("ZIP_CENTRAL_LIMIT", 100)):
            with self.subTest(limit=limit), mock.patch.object(installer, limit, value):
                with self.assertRaisesRegex(ValueError, "too large"):
                    installer.install_assets(self.source, self.game)
        self.assertFalse(self.dest.parent.exists())

    def test_case_insensitive_collision(self):
        one, two = self.source / "menu/UPPER.txt", self.source / "menu/upper.txt"
        one.write_bytes(b"1")
        two.write_bytes(b"2")
        if one.read_bytes() == b"2":
            self.skipTest("case-insensitive host cannot create both spellings")
        with self.assertRaisesRegex(ValueError, "differ only by letter case"):
            installer.install_assets(self.source, self.game)
        self.assertFalse(self.dest.parent.exists())

    def test_path_encoding_size_and_reserved_characters(self):
        for name in ("bad/café.bin", "bad/colon:stream", "bad/space . ",
                     "x" * 256, "bad/dir\\file", "bad\x1b/file"):
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, "Unsupported"):
                installer._archive_path(PurePosixPath(name))
        self.assertEqual(installer._archive_path(Path("a/file (using long names).bin")),
                         "a/file (using long names).bin")

    @skipUnless(os.name != "nt", "creating symlinks requires extra privileges on Windows")
    def test_rejects_symlink(self):
        (self.source / "menu" / "alias").symlink_to("Frontend.txt")
        with self.assertRaisesRegex(ValueError, "Links and special files"):
            installer.install_assets(self.source, self.game)
        self.assertFalse(self.dest.parent.exists())

    @skipUnless(os.environ.get("TMNT_GUI_SMOKE") == "1", "optional real Tk window")
    def test_gui_from_button_to_verified_archive(self):
        import tkinter as tk
        from tkinter import messagebox, ttk

        window = tk.Tk()
        ok, errors = [], []

        def descendants(widget):
            for child in widget.winfo_children():
                yield child
                yield from descendants(child)

        def click_create():
            widgets = list(descendants(window))
            entries = [w for w in widgets if isinstance(w, ttk.Entry)]
            for entry, path in zip(entries, (self.source, self.game)):
                entry.insert(0, str(path))
            next(w for w in widgets
                 if isinstance(w, ttk.Button) and w["text"] == "Create Xbox Asset ZIP").invoke()

        def on_success(*args, **kwargs):
            ok.append(args)
            window.quit()

        def on_error(*args, **kwargs):
            errors.append(args)
            window.quit()

        with (mock.patch.object(tk, "Tk", return_value=window),
              mock.patch.object(messagebox, "showinfo", side_effect=on_success),
              mock.patch.object(messagebox, "showerror", side_effect=on_error)):
            window.after(100, click_create)
            timeout = window.after(10000, window.quit)
            try:
                installer.launch()
            finally:
                window.after_cancel(timeout)
                window.destroy()
        self.assertEqual(errors, [])
        self.assertEqual(len(ok), 1)
        self.assertTrue(self.dest.is_file())
        with ZipFile(self.dest) as archive:
            self.assertEqual(archive.read("worldmap.txt"), self.content["worldmap.txt"])


if __name__ == "__main__":
    main()
