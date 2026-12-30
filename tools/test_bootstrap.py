#!/usr/bin/env python3
"""Check bootstrap against synthetic SDK layouts and an asset-free XBE."""

import io
import json
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from contextlib import chdir
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import bootstrap
import cl
from test_split import DATA, RDATA, TEXT, write_xbe
from xbe import Xbe


class BootstrapTest(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.enterContext(patch.object(bootstrap, "XDK_DIR", self.root / "xdk"))
        self.compiler_dir = self.root / "compiler"
        self.enterContext(patch.dict(bootstrap.COMPILERS, {bootstrap.DEFAULT_COMPILER: (str(self.compiler_dir), "", "")}))
        self.enterContext(patch.object(bootstrap, "CONFIG_DIR", self.root))
        (self.root / "config.json").write_text("{}")
        self.enterContext(patch.object(bootstrap, "BUILD_DIR", self.root))
        for directory in ("TARGET", "SPLIT", "GENERATED", "ORIG"):
            self.enterContext(patch.object(bootstrap, directory + "_DIR", self.root / directory.lower()))

    def test_a_version_is_a_build_string_and_a_program(self):
        for version in bootstrap.versions():
            with self.subTest(version=version):
                self.assertRegex(version, r"^[\d.]+(\.\w+)?/[a-z0-9]+_(xbox|pc)_(debug|symbols|profile)$")
        self.assertEqual(bootstrap.versions()[0], bootstrap.DEFAULT)
        self.assertEqual(bootstrap.build_string("02.09.27.09809"), "02.09.27.09809")
        self.assertEqual(bootstrap.build_string("05241.06.09.21.1534.first_playt"), "05241.06.09.21.1534.first_playt")
        self.assertEqual(bootstrap.build_string(bootstrap.MCC.split("/")[0]), "untracked version Jul 12 2023 20:06:28")

    def test_a_part_of_a_name_is_enough_if_no_other_version_has_it(self):
        known = [*bootstrap.versions(), bootstrap.MCC]
        for text, version in (("09809/halo2_xbox_debug", "02.09.27.09809/halo2_xbox_debug"),
                              ("1808/tool", "11122.07.08.24.1808.main/tool_pc_symbols"),
                              ("02.05.11", "02.05.11.2132/halo2_xbox_profile"),
                              ("untracked", bootstrap.MCC), (bootstrap.DEFAULT, bootstrap.DEFAULT)):
            with self.subTest(text=text):
                self.assertEqual(bootstrap.find(text, known), version)
        with self.assertRaisesRegex(SystemExit, "more than one version(?s:.*)halo2_xbox_debug(?s:.*)halo2_xbox_profile"):
            bootstrap.find("09809/halo2_xbox")
        with self.assertRaisesRegex(SystemExit, "no version"):
            bootstrap.find("tool07")

    def test_an_object_finds_the_folded_functions_of_its_version(self):
        with patch.dict("os.environ"):
            bootstrap.os.environ.pop("HALO2_FOLDED", None)
            path = cl.folded_names("build/02.09.27.09809/halo2_xbox_debug/obj/versions/x/source/main/main.obj")
        self.assertEqual(Path(path), Path("build/02.09.27.09809/halo2_xbox_debug/split/folded.json"))

    def test_compiler_and_includes(self):
        downloaded = self.compiler_dir / "bin/cl.exe"
        headers = bootstrap.XDK_DIR / "include"
        headers.mkdir(parents=True)
        self.assertEqual(bootstrap.compiler(), (downloaded, [self.compiler_dir / "include"]))
        (headers / "XTL.h").write_text("#define _XTL_VER 5849\n", encoding="ascii")
        bootstrap.check_xdk()
        self.assertEqual(bootstrap.compiler(), (downloaded, [headers]))
        sdk_compiler = bootstrap.XDK_DIR / "bin/vc71/CL.Exe"
        sdk_compiler.parent.mkdir(parents=True)
        sdk_compiler.touch()
        self.assertEqual(bootstrap.compiler(), (sdk_compiler, [headers]))

    def test_shared_ninja_compiler_is_independent_of_the_available_headers(self):
        sdk_compiler = bootstrap.XDK_DIR / "bin/vc71/CL.EXE"
        sdk_compiler.parent.mkdir(parents=True)
        sdk_compiler.touch()
        headers = bootstrap.XDK_DIR / "include"
        headers.mkdir()
        self.assertEqual(bootstrap.compiler(), (sdk_compiler, [self.compiler_dir / "include"]))
        (self.root / "config.json").write_text('{"headers":["xdk"]}')
        self.assertEqual(bootstrap.compiler(), (sdk_compiler, [headers]))

    def test_only_one_bootstrap_can_publish_a_generation(self):
        with chdir(self.root):
            with self.assertRaises(KeyboardInterrupt), bootstrap.bootstrap_lock():
                with self.assertRaisesRegex(SystemExit, "other bootstrap"), bootstrap.bootstrap_lock():
                    self.fail("second writer acquired the bootstrap lock")
                raise KeyboardInterrupt
            with bootstrap.bootstrap_lock():
                self.assertTrue(Path("build/bootstrap.lock").is_file())

    def test_wrong_headers_only_version(self):
        headers = bootstrap.XDK_DIR / "include"
        headers.mkdir(parents=True)
        (headers / "xtl.h").write_text("#define _XTL_VER 1234\n", encoding="ascii")
        with self.assertRaisesRegex(SystemExit, "5849"):
            bootstrap.check_xdk()

    def test_havok_version_and_incomplete_download(self):
        with patch.object(bootstrap, "HAVOK_DIR", self.root / "havok"):
            header = bootstrap.HAVOK_DIR / "sdk/include/hkbase/config/hkConfigVersion.h"
            header.parent.mkdir(parents=True)
            version = "#define HAVOK_SDK_VERSION_MAJOR 2\n#define HAVOK_SDK_VERSION_MINOR 0x03\n"
            header.write_text(version + "// HAVOK_SDK_VERSION_POINT 0\n")
            with self.assertRaisesRegex(SystemExit, "HAVOK_SDK_VERSION_POINT"):
                bootstrap.check_havok()
            header.write_text(version + "#define HAVOK_SDK_VERSION_POINT 1\n")
            with self.assertRaisesRegex(SystemExit, "2.3.1"):
                bootstrap.check_havok()
            header.write_text(version + "#define HAVOK_SDK_VERSION_POINT 0\n")
            bootstrap.check_havok()

    def test_rockall_checks_both_interfaces(self):
        with patch.object(bootstrap, "ROCKALL_DIR", self.root / "rockall"):
            headers = bootstrap.ROCKALL_DIR / "interface"
            headers.mkdir(parents=True)
            (headers / "RockallBackEnd.hpp").touch()
            with patch("sys.stdout", new_callable=io.StringIO) as out:
                bootstrap.check_rockall()
                self.assertIn("rockallfrontend.hpp", out.getvalue())
                self.assertNotIn("rockallbackend.hpp", out.getvalue())
            (headers / "RockallFrontEnd.hpp").touch()
            with patch("sys.stdout", new_callable=io.StringIO) as out:
                bootstrap.check_rockall()
                self.assertEqual(out.getvalue(), "")

    def test_originals_require_the_right_build_even_for_a_shared_file_name(self):
        source = self.root / "provided"
        source.mkdir()
        linker_map = source / "sample.map"
        linker_map.write_bytes(b"selected map")
        config = {"executable": "sample", "sha256": {"map": bootstrap.sha256(linker_map)}}
        other = {**config, "sha256": {"map": "0" * 64}}
        installed = bootstrap.ORIG_DIR / linker_map.name
        with patch("sys.stdout", new_callable=io.StringIO) as out:
            self.assertFalse(bootstrap.get_originals(other, source))
            self.assertIn(f"{bootstrap.VERSION}: left out", out.getvalue())
            self.assertIn(str(linker_map), out.getvalue())
            self.assertFalse(installed.exists())
        self.assertTrue(bootstrap.get_originals(config, source))
        self.assertEqual(installed.read_bytes(), b"selected map")
        self.assertTrue(bootstrap.get_originals(config, None))
        installed.write_bytes(b"edited map")
        with self.assertRaisesRegex(SystemExit, "Move the existing file aside"):
            bootstrap.get_originals(config, source)
        self.assertEqual(installed.read_bytes(), b"edited map")

    def test_import_does_not_follow_a_link_to_a_working_map(self):
        source = self.root / "provided"
        source.mkdir()
        linker_map = source / "sample.map"
        linker_map.write_bytes(b"selected map")
        config = {"executable": "sample", "sha256": {"map": bootstrap.sha256(linker_map)}}
        bootstrap.ORIG_DIR.mkdir()
        installed = bootstrap.ORIG_DIR / linker_map.name
        working = self.root / "working.map"
        try:
            installed.symlink_to(working)
        except OSError as error:
            self.skipTest(f"cannot create a symbolic link: {error}")
        with self.assertRaisesRegex(SystemExit, "expected a file"):
            bootstrap.get_originals(config, source)
        self.assertFalse(working.exists())
        working.write_bytes(b"edited map")
        with self.assertRaisesRegex(SystemExit, "SHA-256 mismatch"):
            bootstrap.get_originals(config, source)
        self.assertEqual(working.read_bytes(), b"edited map")
        self.assertTrue(installed.is_symlink())
        working.write_bytes(b"selected map")
        self.assertTrue(bootstrap.get_originals(config, source))

    def test_bad_supplied_map_does_not_install_its_executable(self):
        source = self.root / "provided"
        source.mkdir()
        image = source / "sample.xbe"
        image.write_bytes(b"this build")
        (source / "sample.map").write_bytes(b"another map")
        config = {"executable": "sample",
                  "sha256": {"xbe": bootstrap.sha256(image), "map": "0" * 64}}
        with patch("sys.stdout", new_callable=io.StringIO) as out:
            self.assertFalse(bootstrap.get_originals(config, source))
            self.assertIn("sample.map", out.getvalue())
        self.assertFalse((bootstrap.ORIG_DIR / image.name).exists())

    def test_pinned_reconstructed_map_comes_from_config(self):
        source = self.root / "provided"
        source.mkdir()
        image = source / "sample.xbe"
        image.write_bytes(b"this build")
        linker_map = bootstrap.CONFIG_DIR / "map.txt"
        linker_map.write_bytes(b"reconstruction\r\n")
        config = {"executable": "sample", "reconstructed_map": True,
                  "sha256": {"xbe": bootstrap.sha256(image), "map": bootstrap.sha256(linker_map)}}
        self.assertEqual(bootstrap.original(config, "map"), linker_map)
        self.assertTrue(bootstrap.get_originals(config, source))
        self.assertEqual(list(bootstrap.ORIG_DIR.iterdir()), [bootstrap.ORIG_DIR / image.name])
        (bootstrap.ORIG_DIR / "sample.map").write_bytes(b"old local map")
        self.assertTrue(bootstrap.get_originals(config, None))

        # A supplied map must never replace a missing or edited file in config/.
        (bootstrap.ORIG_DIR / image.name).unlink()
        (source / "map.txt").write_bytes(linker_map.read_bytes())
        linker_map.write_bytes(b"reconstruction\n")
        with self.assertRaisesRegex(SystemExit, "map.txt.*SHA-256"):
            bootstrap.get_originals(config, source)
        self.assertEqual(linker_map.read_bytes(), b"reconstruction\n")
        linker_map.unlink()
        with self.assertRaisesRegex(SystemExit, "map.txt.*Restore"):
            bootstrap.get_originals(config, source)
        self.assertFalse(linker_map.exists())
        self.assertFalse((bootstrap.ORIG_DIR / image.name).exists())
        with patch("sys.stdout", new_callable=io.StringIO):
            self.assertFalse(bootstrap.get_originals(config, None))

    def test_linked_original_directories_are_read_only(self):
        shared = self.root / "shared"
        shared.mkdir()
        source = self.root / "sample.map"
        source.write_bytes(b"working map")
        config = {"executable": "sample", "sha256": {"map": bootstrap.sha256(source)}}
        for part in ("orig", "build", "program"):
            root = self.root / part / "orig"
            folder = root / "build" / "program"
            link = {"orig": root, "build": folder.parent, "program": folder}[part]
            link.parent.mkdir(parents=True)
            try:
                link.symlink_to(shared, target_is_directory=True)
            except OSError as error:
                self.skipTest(f"cannot create a symbolic link: {error}")
            with self.subTest(link=part), patch.object(bootstrap, "ORIG_DIR", folder):
                with self.assertRaisesRegex(SystemExit, "directory link"):
                    bootstrap.get_originals(config, self.root)
                self.assertEqual(list(shared.iterdir()), [])
                self.assertTrue(link.is_symlink())
        (shared / "sample.map").write_bytes(source.read_bytes())
        with patch.object(bootstrap, "ORIG_DIR", folder):
            self.assertTrue(bootstrap.get_originals(config, None))

    def test_failed_import_preserves_the_source_and_existing_destination(self):
        source = self.root / "working.map"
        source.write_bytes(b"working copy")
        target = bootstrap.ORIG_DIR / "sample.map"
        digest = bootstrap.sha256(source)
        with patch.object(bootstrap.shutil, "copyfileobj", side_effect=KeyboardInterrupt):
            with self.assertRaises(KeyboardInterrupt):
                bootstrap.copy_original(source, target, digest)
        self.assertFalse(target.exists())
        with self.assertRaisesRegex(SystemExit, "changed during import"):
            bootstrap.copy_original(source, target, "0" * 64)
        self.assertFalse(target.exists())
        target.write_bytes(b"another copy")
        with self.assertRaises(FileExistsError):
            bootstrap.copy_original(source, target, digest)
        self.assertEqual(target.read_bytes(), b"another copy")
        self.assertEqual(source.read_bytes(), b"working copy")

    def test_folded_build_uses_only_the_configured_map(self):
        folder = self.root / "config" / "build" / "other"
        folder.mkdir(parents=True)
        maps = self.root / "orig" / "build" / "other"
        maps.mkdir(parents=True)
        path = maps / "correct.map"
        path.write_bytes(b"homes")
        (folder / "config.json").write_text(json.dumps({
            "executable": "correct", "sha256": {"map": bootstrap.sha256(path)}}))
        config = {"homes": "build/other"}
        with patch.object(bootstrap, "CONFIG_DIR", self.root / "config" / "another" / "folded"), \
                patch.object(bootstrap, "ORIG_DIR", self.root / "orig" / "another" / "folded"):
            self.assertEqual(bootstrap.homes_of({}), (None, None))
            self.assertEqual(bootstrap.homes_of(config), (path, folder / "symbols.txt"))
            path.rename(maps / "another.map")
            with patch("sys.stdout", new_callable=io.StringIO) as out:
                self.assertEqual(bootstrap.homes_of(config), (None, None))
                self.assertIn("correct.map", out.getvalue())
            path.write_bytes(b"wrong build")
            with self.assertRaisesRegex(SystemExit, "Wrong map"):
                bootstrap.homes_of(config)

    def test_string_table_preserves_order_and_escapes(self):
        path = self.root / "test.xbe"
        write_xbe(path, rdata=b'one\0a"b\\c\0unfinished')
        xbe = Xbe(path)
        text = bootstrap.string_table(xbe, struct.pack("<III", RDATA + 4, RDATA, RDATA))
        self.assertEqual(text, '\t"a\\"b\\\\c",\n\t"one",\n\t"one",\n')
        for data in (b"\0", struct.pack("<I", TEXT), struct.pack("<I", RDATA + 10)):
            with self.subTest(data=data), self.assertRaises(ValueError):
                bootstrap.string_table(xbe, data)

    def test_invalid_extraction_does_not_replace_the_existing_includes(self):
        bootstrap.ORIG_DIR.mkdir()
        bootstrap.SPLIT_DIR.mkdir()
        write_xbe(bootstrap.ORIG_DIR / "test.xbe", rdata=b"abc\0", data_virtual_size=64)
        units = bootstrap.SPLIT_DIR / "units.json"
        config = {"executable": "test", "sha256": {"xbe": "unused"}, "reconstructed_map": True,
                  "extracted_data": {"table.inl": {"symbol": "table", "size": "4"}}}
        original = {"table": {"address": RDATA, "size": 4}}
        units.write_text(json.dumps({"a.obj": original}))
        bootstrap.extract(config)
        path = bootstrap.GENERATED_DIR / "table.inl"
        self.assertEqual(path.read_text(), "\t0x61, 0x62, 0x63, 0x00,\n")
        for invalid in (
            {"a.obj": original, "b.obj": {"table": {"address": DATA, "size": 4}}},
            {"a.obj": {"table": {"address": DATA + 4, "size": 4}}},
            {"a.obj": {"table": {"address": RDATA, "size": 3}}},
            {"a.obj": {}},
        ):
            units.write_text(json.dumps(invalid))
            with self.subTest(invalid=invalid), self.assertRaises(SystemExit):
                bootstrap.extract(config)
        units.write_text(json.dumps({"a.obj": {"table": {"address": DATA, "size": 4}}}))
        config["extracted_data"]["bad.inl"] = {"symbol": "table", "size": "3", "type": "word"}
        with self.assertRaisesRegex(SystemExit, "incomplete word"):
            bootstrap.extract(config)
        self.assertEqual(path.read_text(), "\t0x61, 0x62, 0x63, 0x00,\n")

    def test_failed_split_install_restores_both_objects_and_metadata(self):
        staged = self.root / "staged"
        work, target = staged / "split", staged / "target"
        files = ("image.exe", "units.json", "delink.json", "folded.json", "stamp")
        for directory, value in ((bootstrap.SPLIT_DIR, "old"), (work, "new")):
            directory.mkdir(parents=True)
            for name in files:
                (directory / name).write_text(value)
        for directory, value in ((bootstrap.TARGET_DIR, "old"), (target, "new")):
            directory.mkdir()
            (directory / "test.obj").write_text(value)
        (work / "delink.json").unlink()
        with self.assertRaises(FileNotFoundError):
            bootstrap.install_split(work, target)
        self.assertEqual((bootstrap.TARGET_DIR / "test.obj").read_text(), "old")
        for name in files:
            self.assertEqual((bootstrap.SPLIT_DIR / name).read_text(), "old")
            (work / name).write_text("new")

        # Interrupt just after a rename, while target and units have been replaced.
        rename = Path.rename

        def interrupt(path, destination):
            result = rename(path, destination)
            if path == work / "units.json":
                with self.assertRaisesRegex(SystemExit, "no complete split"):
                    bootstrap.split_generation()
                raise KeyboardInterrupt
            return result

        with patch.object(Path, "rename", interrupt), self.assertRaises(KeyboardInterrupt):
            bootstrap.install_split(work, target)
        self.assertEqual((bootstrap.TARGET_DIR / "test.obj").read_text(), "old")
        for name in files:
            self.assertEqual((bootstrap.SPLIT_DIR / name).read_text(), "old")
            self.assertEqual((work / name).read_text(), "new")

        folded = bootstrap.SPLIT_DIR / "folded.json"
        info = folded.stat()
        (work / "folded.json").write_text("old")
        bootstrap.install_split(work, target)
        self.assertEqual((bootstrap.TARGET_DIR / "test.obj").read_text(), "new")
        self.assertEqual((bootstrap.SPLIT_DIR / "pending").read_text(), "new")
        with self.assertRaisesRegex(SystemExit, "no complete split"):
            bootstrap.split_generation()
        self.assertEqual((info.st_ino, info.st_mtime_ns), (folded.stat().st_ino, folded.stat().st_mtime_ns))
        self.assertFalse(list(self.root.glob("previous-split-*")))

    def test_report_depends_on_the_verified_split(self):
        # A new symbol can change the target without changing objdiff.json or any compiled file.
        config = self.root / "config" / "test" / "example"
        config.mkdir(parents=True)
        source = "versions/test/source/example.cpp"
        (config / "objects.json").write_text(json.dumps({
            "library": {"objects": {source: "example.obj"}, "cflags": "game", "progress_category": "example"}}))
        (config / "symbol_mappings.json").write_text("{}")
        (self.root / source).parent.mkdir(parents=True)
        (self.root / source).touch()
        other = "versions/unselected/source/other.cpp"
        (self.root / other).parent.mkdir(parents=True)
        (self.root / other).touch()
        (config.parent / "unselected").mkdir()
        (config.parent / "unselected/config.json").write_text("{}")
        (config.parent / "unselected/objects.json").write_text(json.dumps({"other": {"objects": {other: "other.obj"}}}))
        bootstrap.TARGET_DIR.mkdir()
        (bootstrap.TARGET_DIR / "example.obj").touch()
        with chdir(self.root), patch.object(bootstrap, "select"), patch.object(bootstrap, "link_libraries"), \
                patch.object(bootstrap, "CONFIG_DIR", config), patch.object(bootstrap, "BUILD_DIR", Path("build")), \
                patch.object(bootstrap, "ROOT", self.root), patch.object(bootstrap, "OBJECT_DIR", Path("build/obj")), \
                patch.object(bootstrap, "SPLIT_DIR", Path("build/split")), patch("sys.stdout", new_callable=io.StringIO) as out:
            bootstrap.SPLIT_DIR.mkdir(parents=True)
            pending = bootstrap.SPLIT_DIR / "pending"
            pending.write_text("new")
            (bootstrap.SPLIT_DIR / "units.json").write_text('{"example.obj":{}}')
            chosen = {"test/example": {"progress_categories": {}, "source_cflags": {}, "extracted_data": {},
                                  "reconstructed_map": True, "cflags": {"game": {"flags": []}}}}
            (config / "config.json").write_text(json.dumps(chosen["test/example"]))
            with patch.object(bootstrap, "write_objdiff", side_effect=OSError), self.assertRaises(OSError):
                bootstrap.generate(chosen)
            self.assertTrue(pending.is_file())
            with self.assertRaisesRegex(SystemExit, "no complete split"):
                bootstrap.split_generation()
            bootstrap.generate(chosen)
            self.assertNotIn("WARNING", out.getvalue())
            self.assertFalse(pending.exists())
            self.assertEqual((bootstrap.SPLIT_DIR / "stamp").read_text(), "new")
            lines = Path("build.ninja").read_text().splitlines()
            rule = next(line for line in lines if ": report |" in line)
            self.assertIn("build/split/stamp", rule.split())
            self.assertIn("build test: phony test/example", lines)
            self.assertIn("build test/example: phony build/obj/versions/test/source/example.obj", lines)
            rule = next(line for line in lines if ": cl " in line)
            self.assertIn("build/split/folded.json", rule.split("|")[1].split())

    def test_build_names_with_spaces_are_escaped_for_ninja(self):
        build = "untracked version"
        version = f"{build}/halo2_pc_debug"
        config = self.root / "config" / version
        config.mkdir(parents=True)
        source = f"versions/{build}/source/example.cpp"
        (config / "objects.json").write_text(json.dumps({
            "library": {"objects": {source: "example.obj"}, "cflags": "game", "progress_category": "example"}}))
        (config / "symbol_mappings.json").write_text("{}")
        (self.root / source).parent.mkdir(parents=True)
        (self.root / source).touch()
        build_dir = Path("build") / version
        target_dir = self.root / build_dir / "target"
        target_dir.mkdir(parents=True)
        (target_dir / "example.obj").touch()
        (self.root / build_dir / "split").mkdir(parents=True)
        chosen = {version: {"progress_categories": {}, "source_cflags": {}, "extracted_data": {},
                            "cflags": {"game": {"flags": []}}}}
        (config / "config.json").write_text(json.dumps(chosen[version]))
        with chdir(self.root), patch.object(bootstrap, "select"), patch.object(bootstrap, "link_libraries"), \
                patch.object(bootstrap, "CONFIG_DIR", config), patch.object(bootstrap, "BUILD_DIR", build_dir), \
                patch.object(bootstrap, "ROOT", self.root), patch.object(bootstrap, "OBJECT_DIR", build_dir / "obj"), \
                patch.object(bootstrap, "TARGET_DIR", target_dir), patch.object(bootstrap, "SPLIT_DIR", build_dir / "split"), \
                patch("sys.stdout", new_callable=io.StringIO):
            bootstrap.generate(chosen)
            lines = Path("build.ninja").read_text().splitlines()
        escaped_build = bootstrap.escape(build)
        escaped_version = bootstrap.escape(version)
        escaped_report = bootstrap.escape((build_dir / "report.json").as_posix())
        self.assertIn(f"build {escaped_build}: phony {escaped_version}", lines)
        self.assertIn(f"build {escaped_version}: phony {bootstrap.escape((build_dir / 'obj' / f'versions/{build}/source/example.obj').as_posix())}", lines)
        self.assertIn(f"  project = {bootstrap.quote([build_dir.as_posix()])}", lines)
        self.assertIn(f"build all: phony {escaped_version}", lines)
        self.assertIn(f"build progress: progress {escaped_report} | tools/progress.py", lines)
        self.assertIn(f"build readme: progress {escaped_report} | tools/progress.py", lines)
        if shutil.which("ninja"):
            result = subprocess.run(["ninja", "-t", "query", build], cwd=self.root, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_reconstructed_map_inventory_has_one_row_per_split_object(self):
        split = {"game/main.obj": {}, "game/extra.obj": {}}
        def project(*targets):
            units = [{"target_path": "target/" + name} for name in targets]
            (self.root / "objdiff.json").write_text(json.dumps({"units": units}))
            return bootstrap.comparison_project(split)

        with patch.object(bootstrap, "CONFIG_DIR", self.root):
            (self.root / "config.json").write_text('{"reconstructed_map": true}')
            self.assertEqual(len(project(*split)["units"]), 2)
            with self.assertRaisesRegex(SystemExit, "missing split objects: game/extra.obj"):
                project("game/main.obj")
            with self.assertRaisesRegex(SystemExit, "duplicate target game/main.obj"):
                project("game/main.obj", "game/main.obj")
            with self.assertRaisesRegex(SystemExit, "split has no other/extra.obj"):
                project("game/main.obj", "other/extra.obj")
            # Older configurations may intentionally omit a data-only object.
            (self.root / "config.json").write_text("{}")
            self.assertEqual(len(project("game/main.obj")["units"]), 1)


if __name__ == "__main__":
    unittest.main()
