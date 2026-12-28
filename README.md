<h1 align="center">Halo 2 Decompilation</h1>

<p align="center">
  A matching decompilation of Halo 2 and its tools: source that compiles to the same code.
</p>

<p align="center">
  <a href="#progress"><img src="https://img.shields.io/badge/Programs_complete-18%20of%2019-brightgreen?style=for-the-badge" alt="Programs complete"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-AGPL--3.0-blue?style=for-the-badge" alt="License: AGPL-3.0"></a>
</p>

<p align="center">
  <a href="https://discord.gg/opence"><img src="docs/discord.svg" alt="Join our Discord" width="470"></a>
</p>

> [!IMPORTANT]
> No game files, SDKs or compilers are included. You need your own copy of a build below.

## Progress

<!-- progress: written by `ninja readme`, do not edit -->
### In progress

| Version | Program | Code matched | Functions |
|---|---|---|--:|
| **may11** | `halo2profile`, May 11 2003 | `███████████████████░` **99.3%** | 6,839 / 6,848 |

### Complete

| Build | | Versions | Functions |
|---|---|---|--:|
| **May 3 2003** [`02.05.03.1968`](versions/02.05.03.1968/source) | Windows | `blam` `guerilla` `sapien` `tool` | 60,593 |
| **May 3 2003** [`02.05.03.1968`](versions/02.05.03.1968/source) | Xbox | `may03` | 10,731 |
| **Sep 15 2004** [`02.09.15.09656`](versions/02.09.15.09656/source) | Xbox | `profile` `symbols` | 46,239 |
| **Sep 27 2004** [`02.09.27.09809`](versions/02.09.27.09809/source) | Windows | `blam04` `guerilla04` `sapien04` `tool04` | 105,920 |
| **Sep 27 2004** [`02.09.27.09809`](versions/02.09.27.09809/source) | Xbox | `sep27` | 19,368 |
| **Mar 20 2007** [`02.09.27.09809_TU1.5`](versions/02.09.27.09809_TU1.5/source) | Xbox | `tu15_debug` | 26,662 identified |
| **Aug 24 2007** [`07.08.24.1808`](versions/07.08.24.1808/source) | Windows | `guerilla07` `halo07` `sapien07` `tool07` | 128,842 |
| **Jul 13 2023** [`1.3248.0.0`](versions/1.3248.0.0/source) | Windows | `mcc_release` | 23,212 identified |
<!-- /progress -->

[What each version is](docs/project.md#the-versions). Code in the 2003 and 2004 Windows programs that had to be reconstructed is marked and listed
for [2003](docs/windows_programs.md#what-is-open) and [2004](docs/windows_programs_2004_open.md); [what a match does not say](docs/vista_2007.md#what-a-match-does-not-say)
for the Vista tools. [Xbox TU 1.5 Debug](versions/02.09.27.09809_TU1.5/source#function-coverage) counts the functions
identified by the reconstructed map and its corrections. [MCC](docs/mcc_2023.md#what-the-percentage-says-and-what-it-does-not) counts only the original Halo 2 functions, not the Anniversary engine, and lists what is not byte-identical.
The numbers of [`may11`](versions/02.05.11.2132/source) are the ones reported with its latest commits.
The project does not link a playable game yet.

## Getting started

You need Python 3.12+, [ninja](https://ninja-build.org/) and the original files of a build, on Linux (x86-64) or Windows.

```shell
python -m pip install -r requirements.txt
python bootstrap.py --orig "path/to/the/build"
ninja symbols    # any version from the tables, or just ninja for all
```

Complete builds also need the Havok, Xbox and Rockall SDKs: see [docs/setup.md](docs/setup.md).
For [TU 1.5 Debug](docs/setup.md#xbox-tu-15-debug), supply `halo2debug.xbe` and use `ninja tu15_debug`.
The [reconstructed map](config/halo2_xbox_02.09.27.09809_Mar_20_2007_debug/map.txt) is included.

## Contributing

Pick a file in `versions/<build>/source`, open this folder in [objdiff](https://github.com/encounter/objdiff) 3.x or run
`python tools/match.py <file>`, and check with `ninja progress` that everything else still matches.
The comparison covers individual functions. What is left: linking the programs, and better names where ours are guesses. Questions are welcome on
[Discord](https://discord.gg/opence).

**Guides:** [Matching](docs/matching.md) · [Setup](docs/setup.md) · [About the project](docs/project.md) ·
[Windows programs 2003](docs/windows_programs.md) · [2004](docs/windows_programs_2004.md) · [Vista 2007](docs/vista_2007.md)

## Credits

@killzone64, <a href="https://github.com/cybersecurity">@cybersecurity</a>, <a href="https://github.com/bnunu">@bnunu</a>, <a href="https://github.com/Zekken01">@Zekken01</a> and <a href="https://github.com/camden-smallwood">@camden-smallwood</a>

## License

[AGPL-3.0](LICENSE), for the code in this repository only; zlib and libtiff keep their own licenses. An unofficial fan project, not made or endorsed by
Microsoft, Bungie or Halo Studios. Halo is a trademark of Microsoft.
