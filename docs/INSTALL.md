# Install GTA Vice City FPV

Fly an FPV drone through Vice City with your own radio, gamepad or keyboard,
on a Mac or a PC.

- **Mac:** [Download libfpv-reVC.zip](https://github.com/hammerill/reVC-mac-fpv/releases/latest/download/libfpv-reVC.zip)
- **PC:** [Download libfpv-VC.zip](https://github.com/hammerill/reVC-mac-fpv/releases/latest/download/libfpv-VC.zip)

## 1. Have the game

**Mac:** you need Apple Silicon (M1 or later) and **GTA Vice City for
macOS** (the reVC build), normally at `/Applications/GTA Vice City.app`.
Start it once to check that it runs.

**PC:** you need GTA Vice City **version 1.0** (`gta-vc.exe`). Newer
versions (1.1, Steam) don't work: the game can fail to start with the mods
below, or the mod stays off and its log says so. A 1.0 `gta-vc.exe` is easy
to find online; put it in the game folder in place of yours (keep a copy of
the old one).

Then install these into the game folder, in this order:

1. **[Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases)**,
   as **`d3d8.dll`**. The releases offer many files and names; Vice City
   needs the 32-bit (x86) loader named `d3d8.dll` (rename it if it comes as
   `dinput8.dll`).
2. **[Mod Loader](https://github.com/thelink2012/modloader)**: you get a
   `modloader` folder in the game folder.
3. **[SkyGFX](https://github.com/aap/skygfx_vc)**, which lets the mod draw
   its goggles picture, OSD and F8 settings (without it the drone still
   flies, but none of that shows). Copy the whole thing, not just one file:
   - `rwd3d9.dll`,
   - `skygfx.asi` and `skygfx.ini`,
   - the `neo` folder.

   Do **not** copy SkyGFX's own `d3d8.dll` (it would replace the ASI loader
   from step 1) or `skygfx.dll`.

## 2. Install

### Mac

1. Open the downloaded `libfpv-reVC.zip`. You get a `libfpv-reVC` folder.
2. Open **Terminal** and run the installer from that folder:

   ```sh
   cd ~/Downloads/libfpv-reVC
   bash install.sh
   ```

   If the game is not in Applications, add its path (you can drag the app
   into the Terminal window): `bash install.sh "/path/to/GTA Vice City.app"`.

The installer copies the drone into the app and makes the game load it at
startup. Hammerill Trainer, if you have it, keeps working.

### PC

Extract `libfpv-VC.zip` into the game's `modloader` folder. You get
`modloader\libfpv\` with `libfpv-VC.asi`, `libfpv-VC.core.dll` and
`libfpv.dll` in it.

## 3. Fly

Start the game, load a save and press **F7**. Tommy launches the drone.

| Key | Action |
|---|---|
| F7 | Launch the drone / end the flight (from the F view: back to the drone) |
| F | Back to Tommy, the drone left flying: walk or drive, F7 goes back to it |
| F8 | Settings: radio setup, rates, OSD, camera, video feed, wind, pilot |
| C | Cycle cameras: FPV, chase, line of sight |
| R | Respawn the drone, repaired |
| Y | Move Tommy to the drone |

- **Radio:** plug it in (USB joystick mode), press F8 and follow the radio
  setup wizard once. Besides arm, it asks for angle mode, beeper, turtle, air
  mode and OSD disable switches; skip any you don't want.
- **Keyboard:** Enter arms, W/S is throttle, A/D is yaw, and the arrow keys
  are pitch and roll.
- **Gamepad:** works too.

## Tune it in Betaflight Configurator

1. In the game, launch the drone with F7.
2. In [Betaflight Configurator](https://app.betaflight.com), open Options and
   turn on **manual connection mode**.
3. Pick **Manual Selection**, enter `ws://localhost:5761` and press Connect.

While Configurator is connected Betaflight won't arm, the same as a real
quad. Keep the motor protocol on PWM and ARM on AUX1.

## Updating

**Mac:** download the newest `libfpv-reVC.zip` and run its `install.sh` the
same way. (Versions before the plugin was renamed to `libfpv-reVC.dylib` are
removed by the installer.)

**PC:** extract the newest `libfpv-VC.zip` over the old one, with the game
closed.

Your settings are kept.

## Uninstalling

**Mac:** run `bash uninstall.sh` from the `libfpv-reVC` folder (with the
app's path if it's not in Applications). Your settings stay in
`~/Library/Application Support/libfpv`, which other libfpv games share;
delete it (and `GTA Vice City.app/Contents/Resources/fpv-data`, from older
versions) to remove everything.

**PC:** delete `modloader\libfpv`. Your settings stay in libfpv's shared
folder (F8 > About shows where), which other libfpv games share.

## Something wrong?

- **F7 does nothing:** look at the log. On a Mac it is `libfpv-reVC.log` in
  `GTA Vice City.app/Contents/Resources/libfpv/` (right-click the app > Show
  Package Contents); if there is none, the plugin wasn't loaded: run
  `install.sh` again. If it says the game build isn't supported, your reVC
  build differs from the one the mod was made for. On a PC it is
  `modloader\libfpv\libfpv-VC.log`; if there is none, the ASI loader or Mod
  Loader isn't installed. If it says the exe isn't 1.0, the mod can't run
  with that version.
- **PC: the game doesn't start or crashes at startup:** check that
  `gta-vc.exe` is version 1.0, and that `d3d8.dll` in the game folder is the
  ASI loader, not the one from the SkyGFX download.
- **PC: the drone flies but there is no OSD, lens or F8 window:** SkyGFX
  isn't fully installed: the game folder needs `rwd3d9.dll`, `skygfx.asi`,
  `skygfx.ini` and the `neo` folder.
- **The game doesn't start:** uninstall the mod and
  [open an issue](https://github.com/hammerill/reVC-mac-fpv/issues) with the
  log attached.
- **Anything else:**
  [open an issue](https://github.com/hammerill/reVC-mac-fpv/issues) and
  attach the log. F8 > About > "Copy build info" copies the
  versions to paste into it.
