# Agent Guide

This is a TheSkyX X2 Rotator plugin for the ZWO CAA Camera Angle Adjuster.
See [README.md](README.md) for user-facing docs, [PROTOCOL.md](PROTOCOL.md)
for the USB HID wire protocol. `tools/re/` is the (historical) reverse-
engineering tooling; nothing in it is part of the plugin build.

## Build & install

Build out of tree: `make OUT=/tmp/<plugin>build check all`. The rclone Drive
mount can't execute binaries, and building there would sync object files to
Drive. `make OUT=<dir> install` installs from that folder. Never cmake. Builds
must be warning-free. The `UI OK.` line confirms the .ui file passed `uic`
validation (only when `uic` is installed).

**Zero runtime dependencies is a hard rule.** The plugin must load on a stock
Windows / macOS / Linux install with nothing extra installed:

- Linux: `-static-libstdc++ -static-libgcc -Wl,--exclude-libs,ALL`; only glibc
  may be NEEDED. CI builds in Debian bullseye and enforces glibc <= 2.31
  (`MAX_GLIBC`). Local builds on newer distros show newer glibc symbols
  from their static libstdc++; that's expected.
- macOS: one universal (arm64 + x86_64) dylib, min 10.13, ad-hoc signed.
  Only `/usr/lib` and `/System/Library` may be linked.
- Windows: MSYS2 MinGW64 with `-static`; only Windows system DLLs may be
  imported (no `libstdc++-6`, `libgcc_s_seh-1`, `libwinpthread-1`).
- Only `sbPlugInName2` and `sbPlugInFactory2` are exported:
  `-fvisibility=hidden`, `PlugInExport` in `main.h`, and the
  `exports.linux` / `exports.macos` linker lists.
- C++11, `-fno-exceptions`.

`make check` runs `scripts/check-deps.sh` (plus any plugin-specific checks)
and is part of `make dist`. Never add a library dependency to get around it.
Vendor the source and compile it in instead.

Targets: Linux x86_64, Linux arm64, macOS universal, Windows x64. All four are
built by `.github/workflows/build.yml`, which also smoke-tests the installers
against a fake TheSkyX folder. Every push to `main` publishes
`v<VERSION_MAJOR>.<commit count>`.

## Kept identical across the X2 plugins

X2-SvBony241Pro, X2-ZWO-CAA-Rotator and X2-ZWO-EFW-FilterWheel share these
files verbatim, or verbatim apart from a marked per-plugin block. Change all
three together:

| File | Per-repo part |
|---|---|
| `Makefile` | settings block at the top, "Per-plugin rules" at the bottom |
| `install.sh` | title line, settings block at the top |
| `install.ps1` | title line, settings block at the top (must stay ASCII, CRLF) |
| `.github/workflows/build.yml` | `env.PLUGIN` |
| `scripts/check-deps.sh`, `version.h`, `x2filelog.h`, `x2dialog.h`, `main.h`, `exports.linux`, `exports.macos`, `install.cmd`, `.gitignore` (above "Per-plugin") | none |
| `grpPlugin` block in the `.ui` | none (copy it verbatim; only indentation differs) |

Version: `<VERSION_MAJOR>.<build>`. `VERSION_MAJOR` is set in the Makefile, and
build is the git commit count, injected as `-DBUILD_NUMBER` by CI.
`driverInfoDetailedInfo()` reports
`<Name> X2 plugin v<ver> (<git hash>). <one-line description>`.

Logging: `logDebug(minLevel, fmt, ...)`; 1=Errors, 2=Commands, 3=Full I/O.
Messages go to TheSkyX's Communication Log (prefixed `[<Plugin>]`) when the
dialog level is >= minLevel, and to `<plugin>.log` in TheSkyX's per-user
folder (`x2filelog.h`). Errors always reach the file.

Dialogs share one frame (see `x2dialog.h`), top to bottom:

1. `lblTitle`: the device's full name.
2. `grpDevice` "Connected Device": `comboDevice` picker (if the plugin has
   one), then `lblModelVal` / `lblFirmwareVal` / `lblSerialVal` (and any
   device-specific rows). Fill them with `x2SetDeviceValue()` from **cached**
   state only: the dialog never talks to the device to populate labels.
3. Device-specific groups.
4. `grpPlugin` "Plugin": Version, Log file, Debug logging
   (`comboDebugLevel`). Filled by `x2FillPluginGroup()`. The XML block is
   identical in every plugin.

Caption labels end in `:` with no space before it; form layouts right-align
captions (`labelAlignment`).

## Architecture

Two-layer design:

| Layer | Files | Purpose |
|---|---|---|
| HID transport | `hidraw_linux.c` (Linux), `third_party/hidapi/{mac,windows}/hid.c` | The hidapi C API, compiled in |
| Device protocol | `caarotator.h/cpp` | CAA commands over the hidapi API; no X2 deps |
| X2 plugin | `x2caarotator.h/cpp` | TheSkyX interfaces; uses `CAARotator` |

**HID transport.** `caarotator.cpp` only calls the hidapi API
(`hid_enumerate`, `hid_open_path`, `hid_send/get_feature_report`, ...).
On macOS/Windows that is vendored hidapi 0.16.0 (IOKit / hid.dll, both part of
the OS). On Linux, hidapi's own backends need libudev or libusb, so
`hidraw_linux.c` implements the same subset on `/dev/hidrawN` ioctls and a
`/sys/class/hidraw` walk instead. If `caarotator.cpp` starts using another
hidapi function, add it to `hidraw_linux.c` (the link uses `-z defs`, so a
missing one fails the build). `-DHID_API_NO_EXPORT_DEFINE` keeps hidapi's
symbols out of the DLL's export table.

**`CAARotator`** — CAA protocol driver:
- `enumerateDevices()` uses `hid_enumerate(VID, PID)` and briefly opens each device to read serial/firmware/type
- `open(path)` / `close()` — `hid_open_path()` / `hid_close()`
- `getState(s)` — calls GET_STATE then GET_STATUS2 (ZWO library open sequence: state flush first to avoid stale STATUS2 data)
- `moveTo(deg)` / `stop()` / `setBeep()` / `setReverse()` / `setMaxDegree()`

**`X2CAARotator`** implements:

| Interface | Purpose |
|---|---|
| `RotatorDriverInterface` | Core API: `position`, `startRotatorGoto`, `isCompleteRotatorGoto`, `endRotatorGoto`, `abort` |
| `ModalSettingsDialogInterface` | Settings dialog: `execModalSettingsDialog` |
| `X2GUIEventInterface` | UI callbacks: `uiEvent` |

Goto state machine: `startRotatorGoto` → `moveTo`; `isCompleteRotatorGoto` polls
`getState().isMoving`; `endRotatorGoto` clears `m_bDoingGoto`.

**Device selection** (`chooseDevice()`):
1. Match `DeviceSerial` against `CAADeviceEntry::serial` (preferred — stable across USB reconnects)
2. Match `DevicePath` against `CAADeviceEntry::path` (hint — stale after replug)
3. First available device (first-time setup / single-device case)

Settings persistence: `BasicIniUtilInterface`, section `"CAARotator"`, keys
`DeviceSerial`, `DevicePath`, `Beep`, `Reverse`, `MaxAngle`, `DebugLevel`.

## Code rules

- **C++11** only (`-std=gnu++11`). No C++14/17. No exceptions. No RTTI except
  `dynamic_cast` in `queryAbstraction`.
- Error returns: `SB_OK` / `ERR_*` from `sberrorx.h`. Never throw.
- Do not add new base classes without updating `queryAbstraction`.
- `licensedinterfaces/` is vendored (Software Bisque copyright). The
  `X2_FLAT_INCLUDES` patch in `x2guiinterface.h` is load-bearing — do not
  upgrade headers without re-verifying it.
- No `SerialPortParams2Interface` — this device is HID, not serial.

## HID protocol summary

All communication via HID feature reports (`HIDIOCSFEATURE`/`HIDIOCGFEATURE`
on Linux):
- Output: 16 bytes — `[0x03][0x7E][0x5A][CMD][params]`
- Input:  17 bytes — `[0x01][0x7E][0x5A][echo][data]`

Key registers (CMD 0x02 QUERY):
- `0x03` GET_STATE: is_moving, angle (BE32 ×10000°), max_angle (BE16 integer°)
- `0x08` GET_STATUS2: beep, reverse, angle, max_angle
- `0x04` GET_INFO: firmware version bytes, type string at byte[8]
- `0x0C` GET_SERIAL: 8-byte serial number

**Response-buffer timing**: GET_INFO and GET_SERIAL are slow registers — the
device updates byte[3] (echo) quickly but leaves bytes[6-16] stale. Always call
GET_STATE before GET_STATUS2 to flush. `CAARotator::getState()` does this
automatically; `query()` retries HIDIOCGFEATURE until the echo matches.

## UI file rules

Widget naming: `lbl` `spin` `combo` `btn` `grp` `chk` prefixes. Caption
labels end in `:` with no space before it ("Debug logging:").

**`pushButtonOK` and `pushButtonCancel` must keep those exact names.** The X2
framework hardcodes them to wire up accept/reject.

**No `QScrollArea`.** Crashes TheSkyX on OK click during dialog teardown.

**Dialog geometry is ignored.** Size is controlled by TheSkyX internally.

## What didn't work

| Approach | Why |
|---|---|
| `QScrollArea` | TSX crashes on OK — X2GUI teardown can't handle the extra container |
| Renaming `pushButtonOK`/`pushButtonCancel` | X2 hardcodes these names |
| Reading GET_STATUS2 before GET_STATE on fresh open | Stale bytes[6-16] from previous slow register causes wrong max_angle/beep/reverse |
| Relying on HIDIOCGFEATURE echo retry alone to fix stale data | Echo matches quickly but data bytes lag — need explicit GET_STATE flush |
| Linking system hidapi (`libhidapi-hidraw`, Homebrew `hidapi`, bundled `hidapi.dll`) | Users had to install it; broke the zero-dependency rule. Replaced by compiled-in transport |
