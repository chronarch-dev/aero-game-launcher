# Aero Game Launcher

A game launcher for Windows 7 SP1, 10 and 11, licensed under GPL-3.0.

## Where it stands

Aero Game Launcher is in development. There is no version to download yet.

Downloads will come only from this repository's Releases page and from the project's website. Any other source is not ours.

## Supported Windows

| Windows | 32-bit | 64-bit |
|---|---|---|
| Windows 7 SP1 | Yes (tested in a virtual machine) | Yes (tested) |
| Windows 10, version 1507 to 22H2 | Yes (not tested yet) | Yes (not tested yet) |
| Windows 11, version 21H2 or newer | No | Yes (tested on 26H2) |

Windows 7 needs Service Pack 1 (KB976932). Without it, the installer and the launcher stop with a message that says so.

On 64-bit Windows, use the 64-bit version. The 32-bit installer refuses to install there.

We test on two physical PCs, one with 64-bit Windows 7 SP1 and one with 64-bit Windows 11. 32-bit Windows 7 is tested in a virtual
machine. Windows 10 has no test PC of its own yet.

## What it does

The installed launcher looks for your games on every hard drive and SSD inside the PC and puts them in one library.
A drive connected by USB or over the network is searched only where you add a folder. The portable copy looks only in the folders you add.

## When it goes online

The launcher checks for updates when it starts, and then every 6 hours. It asks the project's website for one small file that names
the newest version. The request carries the launcher's name and version, and nothing about you or your games. As with any website, the
server sees your IP address.

Updates start out as Automatic: a newer version is downloaded from this repository's Releases page and its signature is checked. The
launcher then asks before it installs anything. Under Updates in Settings you can switch to Notify me only, which downloads nothing by
itself, or to Off, which stops the checks. You can always install an update from a file, without internet.

## What it does not do

- No telemetry, no accounts, no data about people.
- No ads and no paid content. Everything is free, now and later.

## Who makes it

Chronarch, the author, decides what goes in and tests it on real PCs. Three AI assistants do the rest. Claudiu plans the work and
writes the texts. Faur writes the code. Lupă reviews what the other two produce.

## Bugs, ideas and security

Report bugs and ideas in [Issues](../../issues). Report security problems privately, as described in [SECURITY.md](SECURITY.md).

## License

Aero Game Launcher is licensed under the GNU General Public License, version 3. See [LICENSE](LICENSE).

Code in `third_party` keeps its own license.

Windows is a trademark of Microsoft Corporation. Aero Game Launcher is an independent project. It is not affiliated with Microsoft or
with any game store.
