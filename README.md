# SBC Tester (RXDK)

An original Xbox app for testing the **Steel Battalion controller**: every
button, toggle switch, lever, pedal, the tuner dial and the gear lever are
shown on one screen laid out like the controller's panel, and the controller's
button lights are driven from it.

![SBC Tester in demo mode](docs/screenshot-demo.png)

*Demo mode in xemu at 720p (xemu can't emulate the controller: the data is made up).*

Title ID: `0x53424354` ("SBCT").

> **Status:** tested on real controllers (blue and green sets) by three
> Steel Battalion owners. Every control, every light and its colour, the
> sight change direction, all video modes and all four ports work.
>
> **Known issue:** on one tester's console the controller was only detected
> after a regular gamepad had been connected. If yours isn't detected,
> connect a gamepad first. We're still looking into it: the two grey lines
> under "Connect a Steel Battalion controller" show what the console's USB
> stack reports, and a photo of them helps.

## Using it

Plug the controller into any controller port. The screen is laid out like the
controller's three blocks, with the pedals underneath:

- **Left block:** gear lever (5 to R, or "between" gears) with its lights,
  rotation lever, sight change stick (the dot grows when it's pressed), and the
  five toggle switches in their places on the panel.
- **Centre block:** Comm 1–5, the tuner dial (0–12; 13–15 shown in red, as the
  dial has no such positions), the function switches and the weapon controls.
- **Right block:** the aiming lever and the three buttons on it (Main Weapon,
  Lock On, Sub Weapon trigger), Eject (with its striped guard), Cockpit Hatch /
  Ignition / Start, the multi monitor buttons and main monitor zoom.
- **Pedals:** Slide Step, Brake, Accelerator, left to right.
- **OGX-Mini:** its Steel Battalion emulation sends the gear lever as 7–13
  where the real controller sends −2 to 5. The tester shows those as R, N,
  1–5 too, and says "OGX-Mini gear values" in cyan under the gear lever and
  at the bottom right.

Analog values:

- Shown as the games read them, 8-bit: rotation lever and sight change −128 to
  127, aiming lever 0–255, pedals 0–255. The raw 16-bit value is shown under
  each in small grey.
- **Deadzones:** the dark band on each lever, stick and pedal is the range
  Steel Battalion and Line of Contact ignore (taken from the games' code, see
  [docs/ORIGINAL_DEADZONES.md](docs/ORIGINAL_DEADZONES.md)). A value turns
  green once it is outside the deadzone, i.e. once the game would act on it:
  ±26 for the sticks, and from 42 (raw 10752) for the pedals. Useful when
  setting up third-party or homebrew pedals. The aiming lever has no
  deadzone.
- **Pedals as the game reads them:** the thin yellow bar under each pedal is
  the game's own value. The game subtracts 16 (raw 4096) and ignores anything
  under 26, so the bar stays empty until the marker, jumps to 26, and reaches
  239 when the controller shows 255. A pedal that reaches 255 before it
  bottoms out is the pedal's sensor running out of range, not a game deadzone.

Lights:

- Each button's light follows its button, and the gear lights follow the
  lever. On screen, a lit button's frame glows (red or green, as on the
  controller). Main Weapon, Lock On and Sub Weapon have no light, so they get
  a white frame while pressed instead.
- **Light test:** at connect, the lights run through their banks once.
  Holding **START** for 2 seconds (or **X** on a gamepad) steps through:
  **banks** in turn (start-up, monitors, function switches, weapon controls,
  comms, gears), then **one light at a time**, then back to following the
  buttons. The line under the pedals says which bank or light is on.

Video: 1280×720 when the console's video settings allow 720p and an HDTV (or
VGA) AV pack is connected; otherwise 640×480 (progressive when 480p is
allowed), in 16:9 when widescreen is set.

Exit to the dashboard: hold **EJECT** for 2 seconds, or **LT + RT + BACK** on a
gamepad for one second.

**Demo mode:** with no controller connected, press **A** on a gamepad. Every
control moves and the buttons light one at a time, named along the bottom, so
the screen can be checked without the controller. Press A again to stop; it
also stops when a controller is connected. X runs the light test on screen.

## Building

SBC Tester needs Steel Battalion support in RXDK's input library
(`XDEVICE_TYPE_STEEL_BATTALION`). Until that reaches an RXDK release, it is on
branch [`sbc-controller`](https://github.com/ChrisGPlugs/RXDK-Libs/tree/sbc-controller) of
ChrisGPlugs/RXDK-Libs, based on current RXDK. Releases from v1.0.0-beta.3 are
built from that branch merged with `usb-mouse-keyboard` and `compile-cli-exe`
(RXDK's USB mouse and keyboard fixes, and building with the installed RXDK
engine). The older branch `input-devices` also works.

Layout (as in an RXDK workspace):

```
<workspace>/RXDK-Libs           branch sbc-controller
<workspace>/RXDK-Samples        for the app framework and fonts
<workspace>/ports/xbox-sbctester-rxdk
```

You also need the RXDK VS Code extension's toolchain in `C:\ProgramData\RXDK`.

```
pwsh -File tools/build.ps1                        # Release
pwsh -File tools/build.ps1 -Configuration Debug
pwsh -File tools/build.ps1 -LibsRoot D:\src\RXDK-Libs
pwsh -File tools/build.ps1 -Version 1.0.0          # release build
```

If RXDK-Libs' `dist\` is missing or has no Steel Battalion support, the script
builds it first (a full library build, 20–30 minutes). The app is then built
against that `dist\` (through `RXDK_STAGED_SDK`); the installed SDK is not
changed.

The bottom-right corner of the screen shows the build: the release number
(`-Version`, or a `vX.Y.Z` tag on the commit being built), otherwise
`test build <commit>` (with `+` when there are uncommitted changes).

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

Thanks to **Harcroft** for testing on a real Steel Battalion controller, and for
supplying the game's deadzones and the details of how the controller works.
That information shaped this version's layout, light test, 8-bit values and
deadzone display (see [docs/ORIGINAL_DEADZONES.md](docs/ORIGINAL_DEADZONES.md)).
Thanks to **Hunglo90 (Arty)** for testing the v1.0.0-beta.1 pre-release on a
real controller and reporting the console that only found it after a gamepad
was connected. Thanks also to **Rocky5** for suggesting the idea of an SBC
tester, and to the other beta testers for their reports.

The screen, the icon and all code here are our own; no images or code from
those projects are included.
