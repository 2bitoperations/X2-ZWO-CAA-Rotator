# X2 Rotator Driver — ZWO CAA Camera Angle Adjuster

TheSkyX Professional Edition plugin that exposes the ZWO CAA as a **Rotator**
device. It talks to the CAA directly over USB HID. You don't need ZWO's SDK,
ASIStudio, or any other library.

---

## What This Driver Does

- Goto, abort and position readout for TheSkyX's rotator controls
- Picks the CAA by serial number, so it reconnects to the right unit after a
  replug or with more than one CAA attached
- Settings dialog: device selection, beep on move, reverse direction, and max
  angle (180° or 360°), all written to the CAA
- Shows model, firmware and serial of the connected unit

---

## Install

Download the zip for your platform from the
[latest release](https://github.com/2bitoperations/X2-ZWO-CAA-Rotator/releases/latest),
unzip it, and run the installer inside:

| Platform | Zip | Installer |
|---|---|---|
| Windows 10/11, 64-bit | `x2caarotator-<ver>-windows-x64.zip` | double-click `install.cmd` |
| macOS 10.13+, Apple Silicon or Intel | `x2caarotator-<ver>-macos-universal.zip` | `./install.sh` in Terminal |
| Linux x86_64 (glibc 2.31+, e.g. Ubuntu 20.04+) | `x2caarotator-<ver>-linux-x86_64.zip` | `./install.sh` |
| Linux arm64 (Raspberry Pi OS 64-bit bullseye+) | `x2caarotator-<ver>-linux-arm64.zip` | `./install.sh` |

The plugin is a single self-contained library. Nothing else needs to be
installed on any platform.

The installer finds TheSkyX from the location it records on first launch. If
that doesn't work, point it at TheSkyX yourself: `./install.sh --tsx <folder>`,
or `install.ps1 -TsxPath <folder>` on Windows. Uninstall with `--uninstall`
(`-Uninstall` on Windows).

**Linux:** the installer also offers the udev rule (see below). Accept it,
otherwise TheSkyX can't open the CAA.

Restart TheSkyX, then select **ZWO CAA Rotator** under
**Telescope Setup > Rotator**.

---

## Linux udev Rule

The kernel makes the CAA's `/dev/hidrawN` node readable by root only.
[`99-zwocaa.rules`](99-zwocaa.rules) opens it to all users and adds a stable
`/dev/zwocaa` link. `./install.sh` offers to install it; you can also run
`./install.sh --udev-only` or `make udev-install` at any time. Replug the CAA
afterwards.

---

## Build from Source

**TL;DR:** `make clean install`

| Target | What it does |
|---|---|
| `make` | Build the plugin for this OS (validates the .ui file if `uic` is present) |
| `make install` | Build, then run `./install.sh` |
| `make udev-install` | Linux: install the udev rule (sudo) |
| `make check-deps` | Fail if the plugin links anything a stock OS doesn't ship |
| `make dist` | Build, check deps and stage the release folder in `dist/` |
| `make clean` | Remove build artifacts |

Prerequisites: a C/C++ compiler and `make`. That means GCC on Linux, the
Xcode command line tools on macOS, and MSYS2 MinGW64 (`mingw-w64-x86_64-gcc
make`) on Windows. Nothing else is needed. HID access is compiled in:
[`hidraw_linux.c`](hidraw_linux.c) on Linux, and vendored
[hidapi](https://github.com/libusb/hidapi) 0.16.0
([`third_party/hidapi`](third_party/hidapi)) on macOS and Windows.

CI ([`.github/workflows/build.yml`](.github/workflows/build.yml)) builds all
four platforms. Every push to `main` publishes a `v1.<commit count>` release.

---

## Troubleshooting / Log File

Errors are always written to `x2caarotator.log` in TheSkyX's per-user folder,
regardless of the debug setting:

- **macOS / Linux:** `~/Library/Application Support/Software Bisque/TheSkyX Professional Edition/`
- **Windows:** `Documents\Software Bisque\TheSkyX Professional Edition\`

Set **Debug logging** in the settings dialog to *Commands* or *Full I/O* for
more detail. Those messages also appear in TheSkyX's Communication Log window.

**"No ZWO CAA device found" on Linux** almost always means the udev rule is
missing. Check with `ls -l /dev/zwocaa`.

---

## Protocol

See **[PROTOCOL.md](PROTOCOL.md)**. The protocol was reverse-engineered from
ZWO's `libCAARotator`; the tooling and captures used are kept in
[`tools/re/`](tools/re/).

---

## Attribution & License

This project is released under the **GNU General Public License v2.0 or later
(GPL-2.0+)**. See [LICENSE](LICENSE).

Vendored hidapi is used under its BSD license
([`third_party/hidapi/LICENSE-bsd.txt`](third_party/hidapi/LICENSE-bsd.txt)).
TheSkyX X2 interface headers in `licensedinterfaces/` are © Software Bisque.
Contributions welcome via pull request.
