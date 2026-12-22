# SBC Tester (RXDK)

An original Xbox app for testing the **Steel Battalion controller**: every
button, toggle switch, lever, pedal, the tuner dial and the gear lever are
shown on one screen laid out like the controller's panel, and the controller's
button lights are driven from it.

![SBC Tester in demo mode](docs/screenshot-demo.png)

*Demo mode in xemu, which can't emulate the controller: the data is made up.*

Title ID: `0x53424354` ("SBCT").

> **Status:** not yet tested with a real controller. The report layout is
> taken from public descriptions of the controller (see Credits) and
> checked in xemu with demo mode only. Reports from real hardware are
> welcome.

## Using it

Plug the controller into any controller port. The screen shows:

- **Left:** rotation lever, sight change stick (the dot grows when it's
  pressed), gear lever (5 to R, or "between" gears), the five toggle switches.
- **Centre:** Comm 1–5, the tuner dial (0–12; 13–15 shown in red, as the
  dial has no such positions), the function grid and the weapon controls.
- **Right:** multi monitor and main monitor buttons, Eject (with its striped
  guard), Cockpit Hatch / Ignition / Start, the aiming lever and its three
  buttons (Main Weapon, Lock On, Sub Weapon trigger).
- **Bottom:** the three pedals, and the report data in hex (bytes 2–25 of the
  input report) so unknown bits can be checked. The last button that changed
  is named under it.

Lights:

- Each button's light follows its button, and the gear lights follow the
  lever. On screen, a lit button's frame glows.
- **Light test:** at connect, and when **START** is held for 2 seconds (or
  **X** on a gamepad), every light sweeps from off to full and back.

Exit to the dashboard: hold **EJECT** for 2 seconds, or **LT + RT + BACK** on a
gamepad for one second.

**Demo mode:** with no controller connected, press **A** on a gamepad. Every
control moves and the buttons light one at a time, named along the bottom, so
the screen can be checked without the controller. Press A again to stop; it
also stops when a controller is connected.

## Building

SBC Tester needs Steel Battalion support in RXDK's input library
(`XDEVICE_TYPE_STEEL_BATTALION`). Until that reaches an RXDK release, it is on
branch [`sbc-xid`](https://github.com/ChrisGPlugs/RXDK-Libs/tree/sbc-xid) of
ChrisGPlugs/RXDK-Libs.

Layout (as in an RXDK workspace):

```
<workspace>/RXDK-Libs           branch sbc-xid
<workspace>/RXDK-Samples        for the app framework and fonts
<workspace>/ports/xbox-sbctester-rxdk
```

You also need the RXDK VS Code extension's toolchain in `C:\ProgramData\RXDK`.

```
pwsh -File tools/build.ps1                        # Release
pwsh -File tools/build.ps1 -Configuration Debug
pwsh -File tools/build.ps1 -LibsRoot D:\src\RXDK-Libs
```

If RXDK-Libs' `dist\` is missing or has no Steel Battalion support, the script
builds it first (a full library build, 20–30 minutes). The app is then built
against that `dist\` (through `RXDK_STAGED_SDK`); the installed SDK is not
changed.

Output: `out/Release/XISO/SBCTester.iso` for xemu, and
`out/Release/Build/SBCTester/` (`default.xbe` + `Media/`) to copy to an Xbox.

Serial log markers (debug output): `SBCT READY`, `SBCT SCREEN main`,
`SBCT device connected <port>`, `SBCT device removed <port>`,
`SBCT button <n> down|up`, `SBCT gear <n>`, `SBCT demo on|off`,
`SBCT light test`, `SBCT exit`.

`tools/xemu-demo-shot.py` turns on demo mode in a running xemu and takes a
screenshot (see the script for the steps).

## The controller, in brief

USB device 0A7B:D000, XID type 0x80 subtype 0x01. A 26-byte input report
(2-byte header, 39 button bits, aiming lever, rotation lever, sight change
stick, three pedals, tuner, gear) on endpoint 0x82, and a 22-byte output
report on endpoint 0x01 that sets the lights, 4 bits each. The field-by-field
layout is in RXDK-Libs' `xbox.h` (`XINPUT_STEEL_BATTALION`, `XINPUT_SB_*`).

## Licence

GPL-3.0-or-later (see `LICENSE.md`). It uses the RXDK-Samples application
framework and fonts (GPL-3.0-or-later, Team Resurgent), built from an
RXDK-Samples checkout rather than copied here.

## Credits

The report layout comes from public work on the controller:

- [xboxdevwiki: Xbox Input Devices](https://xboxdevwiki.net/Xbox_Input_Devices)
  (Steel Battalion section, including a descriptor dump from a real controller)
- [caosdoar/SteelBattalionDriver](https://github.com/caosdoar/SteelBattalionDriver)
- [jcoutch/steel-battalion-net](https://github.com/jcoutch/steel-battalion-net) (SteelBattalion.NET)
- [OGX-Mini](https://github.com/MegaCadeDev/OGX-Mini-2026), which emulates the controller

The screen, the icon and all code here are our own; no images or code from
those projects are included.
