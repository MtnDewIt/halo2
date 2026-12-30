#!/usr/bin/env python3
"""Summarize the objdiff reports of all versions: print them, or with --readme write them into README.md.

`ninja progress` and `ninja readme` run this. After `ninja -k 0 VERSION`, use
`--built VERSION` for a local comparison that counts unbuilt objects as unmatched.
"""

import argparse
import collections
import datetime
import json
import os
import re
import subprocess
import sys
import urllib.parse
import tempfile
from pathlib import Path

START = "<!-- progress: written by `ninja readme`, do not edit -->"
END = "<!-- /progress -->"
# As wide as the longest program, so that a narrow page does not break a line between an icon and its name: then the badges
# would no longer stand beside their programs.
PROGRAM = "Program" + 6 * "&nbsp;"
OPEN_HEADER = f"### In progress\n\n| Build | Date | Description | {PROGRAM} | Profile | Code matched | Functions |\n|---|---|---|---|---|---|--:|"
BUILDS_HEADER = f"### Builds\n\n| Build | Date | Description | {PROGRAM} | Profile | Functions |\n|---|---|---|---|---|--:|"
BAR = 20
ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))
import bootstrap  # noqa: E402


def build_name(build):
    """The build string as code. The date of an untracked version stands on a second line."""
    return re.sub("^`untracked version ", "`untracked version`<br>`", f"`{bootstrap.build_string(build)}`")


MCC = f"[{build_name(bootstrap.MCC.split('/')[0])}]"
# What each folder in versions/ is, and when it was built. The programs of a build are seconds or minutes apart, so the time is that of
# the game, and of the first one in the line if it has two profiles. It is local time where the build was made.
BUILDS = {
    "02.05.03.1968": ("May 3 2003 23:54:15", "Pre-E3 2003 build"),
    "02.05.11.2132": ("May 11 2003 00:11:07", "E3 2003 demo"),
    "02.09.15.09656": ("Sep 15 2004 03:37:50", "Pre-release build"),
    "02.09.27.09809": ("Sep 27 2004 19:20:56", "Original release"),
    "02.09.27.09809 Auto Update 5": ("Mar 20 2007 20:14:28", "Xbox version 1.5"),
    "11122.07.08.24.1808.main": ("Aug 24 2007 18:10:17", "Halo 2 Vista Update 2"),
    "untracked version Jul 12 2023 20.06.28": ("Jul 12 2023 20:06:28", "Halo MCC build"),
}
# An update for the Xbox keeps the build string of the original release. This stands below it. The star is for the note under the table in README.md.
UPDATES = {"02.09.27.09809 Auto Update 5": r"Auto Update 5\*"}
# Builds that nobody has begun to decompile, so their lines name no programs. The build strings of Halo 2 Vista give the time in
# hours and minutes. The older ones give no time.
PLANNED = {
    "02.01.07.4998": ("Jan 7 2004", "Multiplayer alpha"),
    "02.05.05.06966": ("May 5 2004", "E3 2004 multiplayer demo"),
    "02.06.28.07902": ("Jun 28 2004", "Multiplayer beta"),
    "11028.07.03.23.1927.main": ("Mar 23 2007 19:27", "Halo 2 Vista review copy"),
    "11081.07.04.30.0934.main": ("Apr 30 2007 09:34", "Halo 2 Vista release"),
    "11091.07.05.11.1104.main": ("May 11 2007 11:04", "Halo 2 Vista Update 1"),
}
PLATFORMS = {"xbox": "Xbox", "pc": "Windows"}
PROFILES = {"debug": "c0392b", "symbols": "2471a3", "profile": "7d3c98"}

# A version in the tables. The functions of one with a reconstructed map are those identified so far.
Program = collections.namedtuple("Program", "version source identified")


class Total:
    def __init__(self):
        self.code = self.matched_code = self.functions = self.matched_functions = self.files = self.matched_files = 0

    def add(self, measures):
        get = lambda key: int(measures.get(key, 0))
        self.code += get("total_code")
        self.matched_code += get("matched_code")
        self.functions += get("total_functions")
        self.matched_functions += get("matched_functions")
        self.files += 1
        # A file with nothing but tables counts by its data.
        what = "functions" if get("total_functions") else "data"
        self.matched_files += get(f"total_{what}") > 0 and get(f"matched_{what}") == get(f"total_{what}")

    @property
    def percent(self):
        return 100 * self.matched_code / self.code if self.code else 0.0


def percent_text(total, digits=2):
    """Rounded down, so that 100% means all of it, and never 0 when something matches."""
    if not total.code:
        return "no code"
    scale = 10 ** digits
    value = 100 * scale * total.matched_code // total.code / scale
    return f"<{1 / scale:.{digits}f}%" if total.matched_code and not value else f"{value:.{digits}f}%"


def bar(total):
    filled = BAR * total.matched_code // total.code if total.code else 0
    return "█" * filled + "░" * (BAR - filled)


def collect(report):
    overall, folders = Total(), collections.defaultdict(Total)
    for unit in report["units"]:
        overall.add(unit["measures"])
        folders[unit["metadata"]["source_path"].split("source/", 1)[1].split("/")[0]].add(unit["measures"])
    return overall, dict(sorted(folders.items()))


def built_project(folder, version, plan, project):
    """Keep every target, comparing only objects that Ninja would leave alone."""
    units = project["units"]
    sources = {u["metadata"]["source_path"] for u in units}
    stale = set()
    prefix = f"CL {version} "
    for line in plan.splitlines():
        line = line.replace("\\", "/")
        if line == "ninja: no work to do.":
            continue
        # The standalone VC2005 PCH rule has no version in its description.
        # Ninja lists its dependent object jobs separately.
        if line.startswith("CL  versions/") and line.endswith(".h"):
            continue
        source = line.removeprefix(prefix).strip("\"'")  # Ninja quotes a path with a space
        if not line.startswith(prefix) or source not in sources:
            raise SystemExit(f"Unexpected Ninja output: {line}")
        stale.add(source)

    # The temporary project sits one directory below the original one.
    project["build_base"] = project["build_target"] = False
    for unit in units:
        unit["target_path"] = "../" + unit["target_path"]
        if "base_path" in unit:
            if unit["metadata"]["source_path"] in stale or not (folder / unit["base_path"]).is_file():
                del unit["base_path"]
            else:
                unit["base_path"] = "../" + unit["base_path"]
    return project


def compare_built(version, verify=False):
    os.chdir(ROOT)
    bootstrap.select(version)
    version, folder = bootstrap.VERSION, bootstrap.BUILD_DIR
    if verify:
        import verify_matches
        if version != verify_matches.AUTO_UPDATE_5:
            raise SystemExit(f"--verify is only supported for {verify_matches.AUTO_UPDATE_5}")
    if not (folder / "objdiff.json").is_file():
        raise SystemExit(f"Run bootstrap.py with the originals for {version} first")
    generation = bootstrap.split_generation()
    plan = subprocess.check_output(["ninja", "-n", version], text=True, env={**os.environ, "NINJA_STATUS": ""})
    project = built_project(folder, version, plan, bootstrap.comparison_project())
    units = project["units"]
    built = sum("base_path" in u for u in units)
    with tempfile.TemporaryDirectory(dir=folder) as work:
        path = Path(work) / "report.json"
        (path.parent / "objdiff.json").write_text(json.dumps(project), encoding="utf-8")
        subprocess.run([bootstrap.tool("objdiff-cli"), "report", "generate", "-p", work, "-o", path], check=True)
        report = json.loads(path.read_text(encoding="utf-8"))
        if sorted(u["name"] for u in units) != sorted(u["name"] for u in report["units"]):
            raise SystemExit("Object inventory changed during comparison")
        if verify:
            verify_matches.verify(project, report, work)
    if generation != bootstrap.split_generation():
        raise SystemExit(f"{version}: the split changed during comparison. Rerun after bootstrap.py finishes.")
    print(f"Local comparison: {built} / {len(units)} objects up to date. Missing or stale objects count as unmatched.")
    return program_of(version), *collect(report)


def program_of(version):
    folder = ROOT / "config" / version
    source = bootstrap.folder_of((folder / "objects.json").read_text(encoding="utf-8")) + "source"
    config = bootstrap.load_json(folder / "config.json")
    return Program(version, source, config.get("reconstructed_map") or config.get("identified", False))


def version_of(report):
    """The version of a report, which is build/<version>/report.json."""
    return "/".join(report.parent.parts[-2:])


def moment(date):
    """A date, with or without a time, for the order of the builds."""
    return datetime.datetime.strptime(date, ("%b %d %Y", "%b %d %Y %H:%M", "%b %d %Y %H:%M:%S")[date.count(":")])


def about(date, description):
    """The columns for the date, with the time on a second line where it is known, and for what a build is."""
    month, day, year, *time = date.split()
    return f"{'<br>'.join([f'{month}&nbsp;{day}&nbsp;{year}', *time])} | {description}"


def build_text(program):
    """The build with a link to its source | its date | what it is."""
    build, folder = program.version.split("/")[0], program.source.split("/")[1]
    update = f"<br>{UPDATES[folder]}" if folder in UPDATES else ""
    return f"[{build_name(build)}]({urllib.parse.quote(program.source)}){update} | {about(*BUILDS[folder])}"


def name_text(build, name, platform):
    """The program with the icon that its platform had at the time."""
    if platform == "xbox":
        icon = "xbox"
    elif build == bootstrap.MCC.split("/")[0]:
        icon = "windows"
    else:
        icon = "windows_vista" if build.startswith("11") else "windows_xp"  # Halo 2 Vista is 11122
    return f'<img src="docs/icons/{icon}.svg" width="14" height="14" alt="{PLATFORMS[platform]}">&nbsp;{name}'


def program_text(program):
    """The program with its icon | a badge for the profile. The icon stands first and the badge in a column of its own, so that both
    line up under each other."""
    build, name = program.version.split("/")
    name, platform, profile = name.split("_")
    return (name_text(build, name, platform),
            f'<img src="https://img.shields.io/badge/{profile}-{PROFILES[profile]}" height="16" alt="{profile}">')


def markdown(results):
    """Two tables: a line with a bar for each program in progress, and a line for each build with its complete programs, or a planned one.
    Auto Update 5 has the build string of the original release and a source of its own, so it has a line of its own, too."""
    open_, complete = [], collections.defaultdict(list)
    for program, t, _ in results:
        if t.matched_code == t.code and t.matched_functions == t.functions and t.matched_files == t.files:
            complete[program.source].append((program, t.functions))
        else:
            open_.append(f"| {build_text(program)} | {' | '.join(program_text(program))} | `{bar(t)}` **{percent_text(t, 1)}** "
                         f"| {t.matched_functions:,} / {t.functions:,} |")
    lines = []
    if open_:
        lines += [OPEN_HEADER, *open_, ""]
    rows = {}
    for build, (date, description) in PLANNED.items():
        rows[moment(date), build] = f"| {build_name(build)} | {about(date, description)} | | | not yet decompiled |"
    for source, found in complete.items():
        found.sort(key=lambda item: ("_xbox_" not in item[0].version, item[0]))  # the game for the Xbox first
        names = " | ".join(map("<br>".join, zip(*(program_text(program) for program, _ in found))))
        count = sum(functions for _, functions in found)
        note = " identified" if any(program.identified for program, _ in found) else ""
        folder = source.split("/")[1]
        rows[moment(BUILDS[folder][0]), folder] = f"| {build_text(found[0][0])} | {names} | {count:,}{note} |"
    if rows:
        lines += [BUILDS_HEADER, *(rows[key] for key in sorted(rows))]
    return "\n".join(lines).rstrip(), sum(map(len, complete.values()))


def is_complete(row):
    """Only a line of the first table has a bar."""
    return "█" not in row and "░" not in row


def split_mcc(text):
    """The table without the MCC line, and that line. It stands in the table of the builds when all of it is written."""
    lines = text.strip().split("\n")
    row = next((line for line in lines if line.startswith(f"| {MCC}")), None)
    text = "\n".join(line for line in lines if line != row)
    for header in (OPEN_HEADER, BUILDS_HEADER):
        # A header that lost its only line goes, too.
        text = "\n\n".join(part for part in re.split(r"\n\n(?=### )", text) if part.strip() != header)
    return text, row


def place_mcc(text, row):
    if not is_complete(row):
        return text.replace(OPEN_HEADER, f"{OPEN_HEADER}\n{row}") if OPEN_HEADER in text else f"{OPEN_HEADER}\n{row}\n\n{text}"
    # The newest build is the last line of the last table.
    return f"{text}\n{row}" if BUILDS_HEADER in text else f"{text}\n\n{BUILDS_HEADER}\n{row}"


def update_readme(path, text=None, badge=None, *, mcc_row=None):
    readme = path.read_text(encoding="utf-8")
    if readme.count(START) != 1 or readme.count(END) != 1:
        raise SystemExit(f"{path}: expected one `{START}` and one `{END}`")
    before, rest = readme.split(START)
    old, after = rest.split(END)
    # MCC and ninja readme refresh different rows of the same generated table.
    old, old_row = split_mcc(old)
    if mcc_row is not None:
        text = old
        previous = re.search(r"badge/Programs_complete-(\d+)%20of%20(\d+)-", before)
        if not previous:
            raise SystemExit(f"{path}: missing programs badge")
        done, count = map(int, previous.groups())
        if old_row:
            done, count = done - is_complete(old_row), count - 1
    else:
        mcc_row = old_row
        done, count = map(int, badge.split("%20of%20"))
    if mcc_row:
        text = place_mcc(text, mcc_row)
        done, count = done + is_complete(mcc_row), count + 1
    updated = f"{before}{START}\n{text}\n{END}{after}"
    updated = re.sub(r"(badge/Programs_complete-)[^-]*-", lambda m: f"{m[1]}{done}%20of%20{count}-", updated)
    if updated != readme:
        path.write_text(updated, encoding="utf-8", newline="\n")
        print(f"Updated {path}")
    else:
        print(f"{path} is up to date")


def mcc_progress(readme):
    """Update the MCC row using the same byte-based scale as the other programs."""
    import mcc
    from contextlib import chdir

    t = Total()
    with chdir(ROOT):
        t.matched_functions, _, t.matched_code = mcc.compare()
        t.functions, t.code = mcc.inventory(cache=True)
    print(f"{bootstrap.MCC}: {t.matched_functions:,} / {t.functions:,} functions, {percent_text(t, 3)} of the code byte for byte")
    row = markdown([(Program(bootstrap.MCC, (mcc.VERSION / "source").as_posix(), True), t, {})])[0].splitlines()
    row = next(line for line in row if line.startswith(f"| {MCC}"))
    if not readme:
        return print(row)
    update_readme(readme, mcc_row=row)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("reports", type=Path, nargs="*")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--readme", type=Path, help="write the summary into this file instead of printing it")
    mode.add_argument("--built", metavar="VERSION", help="compare the up-to-date objects of this version")
    parser.add_argument("--verify", action="store_true", help="check --built 09809/halo2_xbox_debug matches against the original XBE bytes")
    parser.add_argument("--mcc", action="store_true", help="build and report just the July 2023 MCC map")
    args = parser.parse_args()
    if args.mcc:
        if args.reports or args.built or args.verify:
            parser.error("--mcc accepts only --readme")
        return mcc_progress(args.readme)
    if bool(args.built) == bool(args.reports):
        parser.error("specify report paths or --built VERSION")
    if args.verify and not args.built:
        parser.error("--verify requires --built VERSION")
    if args.built:
        results = [compare_built(args.built, args.verify)]
    else:
        results = [(program_of(version_of(path)), *collect(json.loads(path.read_text(encoding="utf-8")))) for path in args.reports]
    if args.readme:
        text, complete = markdown(results)
        update_readme(args.readme, text, f"{complete}%20of%20{len(results)}")
        return
    for program, overall, folders in results:
        print(program.version)
        for name, t in [*folders.items(), ("total", overall)]:
            print(f"{name:<14} {t.matched_functions:>6} / {t.functions:<6} functions   {percent_text(t, 3):>8} of code   "
                  f"{t.matched_files:>3} / {t.files} files")


if __name__ == "__main__":
    main()
