"""Local progress must include every original and never count a stale object."""

import io
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import match
import progress


class ScoreTest(unittest.TestCase):
    def test_only_an_exact_match_displays_as_complete(self):
        self.assertEqual(match.score_text(100), "100.00%")
        self.assertEqual(match.score_text(99.99502), "99.99502%")
        self.assertEqual(match.score_text(99.7, 0), "99.7%")
        self.assertEqual(match.score_text(0.001), "0.001%")
        self.assertEqual(match.score_text(0), "0.00%")
        self.assertEqual(match.score_text(85.4321), "85.43%")

    def test_mapped_diff_keeps_raw_operands_and_real_project_scores(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            target, base = root / "left.obj", root / "right.obj"
            mappings = {"original": "ours"}
            raw = {"left": {"symbols": [{"name": "original", "match_percent": 57},
                                        {"name": "caller", "match_percent": 98}]},
                   "right": {"symbols": [{"name": "ours"}, {"name": "caller"}]}}
            scores = [{"name": "original", "fuzzy_match_percent": 57},
                      {"name": "caller", "fuzzy_match_percent": 100}]

            def run(command, **kwargs):
                folder = Path(command[command.index("-p") + 1])
                project = json.loads((folder / "objdiff.json").read_text(encoding="utf-8"))
                self.assertFalse(project["build_base"] or project["build_target"])
                unit, = project["units"]
                self.assertEqual(unit["symbol_mappings"], mappings)
                self.assertEqual(Path(unit["base_path"]), base.resolve())
                self.assertEqual(Path(unit["target_path"]), target.resolve())
                result = raw if command[1] == "diff" else {"units": [{"functions": scores}]}
                Path(command[command.index("-o") + 1]).write_text(json.dumps(result), encoding="utf-8")

            with patch("match.subprocess.run", side_effect=run):
                result = match.diff(target, base, root / "diff.json", mappings)
            changed, caller = result["left"]["symbols"]
            self.assertEqual(changed["project_percent"], 57)
            self.assertEqual(caller["project_percent"], 100)
            with patch("sys.stdout", new_callable=io.StringIO) as out:
                match.show(changed, result["right"]["symbols"][0], False)
                match.show(caller, result["right"]["symbols"][1], False)
            self.assertIn("mapped to ours", out.getvalue())
            self.assertIn("100.00% (raw diff: 98.00%)", out.getvalue())
            self.assertEqual(list(root.iterdir()), [root / "diff.json"])


class BuiltProjectTest(unittest.TestCase):
    def test_missing_stale_and_unimplemented_units(self):
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            units = []
            for name in ("current", "missing", "stale", "unimplemented"):
                unit = {"name": name, "target_path": f"target/{name}.obj",
                        "metadata": {"source_path": f"versions/test/source/{name}.cpp"}}
                if name != "unimplemented":
                    unit["base_path"] = f"{name}.obj"
                if name in ("current", "stale"):
                    (folder / unit["base_path"]).touch()
                units.append(unit)
            units[0]["symbol_mappings"] = {"original": "recovered"}
            original = json.dumps({"units": units, "build_base": True, "build_target": False})
            plan = "CL  versions/test/source/precompiled.h\nCL test versions\\test\\source\\stale.cpp\n"
            result = progress.built_project(folder, "test", plan, json.loads(original))
            self.assertFalse(result["build_base"] or result["build_target"])
            self.assertEqual([u["target_path"] for u in result["units"]], ["../" + u["target_path"] for u in units])
            self.assertEqual([u.get("base_path") for u in result["units"]], ["../current.obj", None, None, None])
            self.assertEqual(result["units"][0]["symbol_mappings"], units[0]["symbol_mappings"])
            for plan in ("CL test unknown.cpp", "CL other versions/test/source/current.cpp", "unexpected"):
                with self.subTest(plan=plan), self.assertRaises(SystemExit):
                    progress.built_project(folder, "test", plan, json.loads(original))

    def test_clean_build(self):
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            unit = {"name": "game", "base_path": "game.obj", "target_path": "target/game.obj",
                    "metadata": {"source_path": "versions/test/source/game.cpp"}}
            (folder / "game.obj").touch()
            result = progress.built_project(folder, "test", "ninja: no work to do.\n", {"units": [unit]})
            self.assertEqual(result["units"][0]["base_path"], "../game.obj")

    def test_ninja_quotes_a_path_with_a_space(self):
        source = "versions/02.09.27.09809 Auto Update 5/source/game.cpp"
        for quote in "\"'":  # on Windows and elsewhere
            with self.subTest(quote=quote), tempfile.TemporaryDirectory() as work:
                (Path(work) / "game.obj").touch()
                unit = {"name": "game", "base_path": "game.obj", "target_path": "target/game.obj", "metadata": {"source_path": source}}
                result = progress.built_project(Path(work), "test", f"CL test {quote}{source}{quote}\n", {"units": [unit]})
                self.assertNotIn("base_path", result["units"][0])

    def test_verify_requires_the_built_update(self):
        with patch("sys.argv", ["progress.py", "report.json", "--verify"]), \
                patch("sys.stderr", new_callable=io.StringIO) as err, self.assertRaises(SystemExit):
            progress.main()
        self.assertIn("--verify requires --built VERSION", err.getvalue())

        for version in ("1808/tool", "09809/halo2_xbox_profile"):
            with self.subTest(version=version):
                result = subprocess.run([sys.executable, "-B", "tools/progress.py", "--built", version, "--verify"],
                                        cwd=progress.ROOT, capture_output=True, text=True)
                self.assertEqual(result.returncode, 1)
                self.assertEqual(result.stderr.strip(), "--verify is only supported for 02.09.27.09809/halo2_xbox_debug")


class ReadmeTest(unittest.TestCase):
    def test_in_progress_rows_and_complete_builds(self):
        results = []
        for version, tree, matched in (
            ("02.09.27.09809/halo2_xbox_debug", "02.09.27.09809 Auto Update 5", 1),
            ("02.09.15.09656/tool_pc_debug", "02.09.15.09656", 2),
            ("02.09.15.09656/halo2_xbox_symbols", "02.09.15.09656", 2),
            ("02.09.15.09656/halo2_xbox_profile", "02.09.15.09656", 2),
        ):
            total = progress.Total()
            total.add({"total_code": 2, "matched_code": matched, "total_functions": 2, "matched_functions": matched})
            results.append((progress.Program(version, f"versions/{tree}/source", "Auto Update" in tree), total, {}))
        text, complete = progress.markdown(results)

        self.assertEqual(complete, 3)
        line = {version.version: ' | '.join(progress.program_text(version)) for version, _, _ in results}
        self.assertRegex(line["02.09.27.09809/halo2_xbox_debug"], r'^<img .*icons/xbox\.svg.* alt="Xbox">&nbsp;halo2 \| <img .*badge/debug-.* alt="debug">$')
        update = f"| [`02.09.27.09809`](versions/02.09.27.09809%20Auto%20Update%205/source)<br>Auto Update 5\\* | Mar&nbsp;20&nbsp;2007<br>20:14:28 | Xbox version 1.5 | {line['02.09.27.09809/halo2_xbox_debug']} |"
        self.assertIn(f"{progress.OPEN_HEADER}\n{update} `██████████░░░░░░░░░░` **50.0%** | 1 / 2 |", text)
        # A build has one line, and both columns have a line for each of its programs.
        names, badges = zip(*(progress.program_text(results[i][0]) for i in (3, 2, 1)))
        self.assertIn(f"| [`02.09.15.09656`](versions/02.09.15.09656/source) | Sep&nbsp;15&nbsp;2004<br>03:37:50 | Pre-release build | {'<br>'.join(names)} | {'<br>'.join(badges)} | 6 |", text)
        self.assertEqual(text.count("[`02.09.15.09656`]"), 1)
        # A planned build is in the table and does not count.
        self.assertRegex(text, r"\| `11081\.07\.04\.30\.0934\.main` \| Apr&nbsp;30&nbsp;2007<br>09:34 \| Halo 2 Vista release \| \| \| not yet decompiled \|")
        # A build without a known time has only its date.
        self.assertIn("| `02.01.07.4998` | Jan&nbsp;7&nbsp;2004 | Multiplayer alpha |", text)
        completed, _ = progress.markdown([(results[0][0], results[1][1], {})])
        self.assertIn(f"{update} 2 identified |", completed)

    def test_every_version_has_an_icon_and_a_badge(self):
        for version in [*progress.bootstrap.versions(), progress.bootstrap.MCC]:
            with self.subTest(version=version):
                icon = progress.re.search(r'src="(docs/[^"]+)"', progress.program_text(progress.Program(version, "", False))[0])[1]
                self.assertTrue((progress.ROOT / icon).is_file())
                era = ("xbox" if "_xbox_" in version else "windows" if version == progress.bootstrap.MCC
                       else "windows_vista" if version.startswith("11122.") else "windows_xp")
                self.assertEqual(icon, f"docs/icons/{era}.svg")
        self.assertEqual(progress.version_of(Path("build/02.05.03.1968/tool_pc_debug/report.json")), "02.05.03.1968/tool_pc_debug")
        self.assertEqual(progress.program_of("02.09.27.09809/halo2_xbox_debug"),
                         ("02.09.27.09809/halo2_xbox_debug", "versions/02.09.27.09809 Auto Update 5/source", True))

    def test_an_update_stands_behind_the_original_release(self):
        results = [(progress.program_of(f"02.09.27.09809/halo2_xbox_{profile}"), progress.Total(), {}) for profile in ("debug", "profile")]
        text, _ = progress.markdown(results)
        self.assertLess(text.index("Original release"), text.index("Auto Update 5"))

    def test_builds_stand_in_the_order_of_their_dates(self):
        mcc = progress.bootstrap.MCC
        programs = [progress.Program(mcc, f"versions/{mcc.split('/')[0]}/source", True), *map(progress.program_of, progress.bootstrap.versions())]
        text, _ = progress.markdown([(program, progress.Total(), {}) for program in programs])
        builds = progress.re.findall(r"^\| \[?`([^`]+)`", text, progress.re.M)
        self.assertEqual(builds, [
            "02.05.03.1968", "02.05.11.2132", "02.01.07.4998", "02.05.05.06966", "02.06.28.07902", "02.09.15.09656", "02.09.27.09809",
            "02.09.27.09809", "11028.07.03.23.1927.main", "11081.07.04.30.0934.main", "11091.07.05.11.1104.main",
            "11122.07.08.24.1808.main", "untracked version"])
        self.assertIn("\n| [`untracked version`<br>`Jul 12 2023 20:06:28`](versions/untracked%20version%20Jul%2012%202023%2020.06.28/source) | ", text)

    def test_every_source_folder_has_a_description(self):
        self.assertEqual(sorted(progress.BUILDS), sorted(p.parent.name for p in (progress.ROOT / "versions").glob("*/source")))

    def test_a_new_table_replaces_the_old_one(self):
        text, complete, results = "### Complete\n\nnew", 3, range(4)
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "README.md"
            path.write_text(f"badge/Programs_complete-2%20of%203-green\n{progress.START}\nold\n{progress.END}\n",
                            encoding="utf-8")
            with patch("sys.stdout", new_callable=io.StringIO):
                progress.update_readme(path, text, f"{complete}%20of%20{len(results)}")
            self.assertEqual(path.read_text(encoding="utf-8"),
                             f"badge/Programs_complete-3%20of%204-green\n{progress.START}\n{text}\n{progress.END}\n")


if __name__ == "__main__":
    unittest.main()
