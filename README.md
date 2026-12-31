# GTA Vice City FPV (macOS and PC)

<p><img src="revc-mac-fpv.gif" alt="reVC FPV" width=512></p>

Fly an FPV drone through Vice City with a radio, gamepad or keyboard, on a Mac or a PC. Press F7
and Tommy launches a quad from the ground in front of him. It is simulated
by [libfpv](https://github.com/hammerill/libfpv), which runs real Betaflight
firmware, so rates, angle mode, air mode, arming and turtle mode behave as
they do on a real quad.

This is a plugin for **reVC**, the macOS (Apple Silicon) recompilation of
GTA Vice City (`GTA Vice City.app`), where it is self-contained: nothing else
to install. It also runs in the **PC version** (`gta-vc.exe` 1.0) as an ASI
mod; see [The PC version](#the-pc-version). PC support is new.

## Features

- **Real Betaflight** in the loop, with your rates, modes and tuning. Set up
  your radio once in the F8 overlay's wizard. Betaflight Configurator can
  connect too.
- **Three cameras**: FPV (the goggles view, with a fisheye lens and full
  roll), chase and line of sight from where Tommy stands. The chase and line
  of sight views show a small 5" quad.
- **Betaflight OSD** in the FPV view: battery, cell voltage, current, flight
  timer and mode. The GPS elements work too; home is Tommy. A quad with an HD
  VTX shows the HD OSD, in the goggles' own font.
- **Collides with the world**: buildings, the ground, cars, peds and props,
  through the game's own line-of-sight test.
- **Crash effects**: a fast hit hurts a ped (as if Tommy rammed them), dents
  a car or shoves a prop.
- **The city follows the drone**: buildings, collision, traffic and
  pedestrians stream in wherever you fly, while Tommy stands at his spot as
  the pilot, radio in hand.
- **The world treats the drone as Tommy**: a few metres out, Tommy goes along
  with it, unseen and unhurt, so the drone picks up pickups, flies through
  doors into interiors, and draws the police. Mission markers ignore the
  drone: missions start only for Tommy himself. He still shows at his spot and
  goes back there when the drone returns or the flight ends.
- **Motor sound** from libfpv's synthesizer.
- **Clean view**: nothing of the game's own UI over the goggles' picture
  (HUD, radar, radio station name, messages, subtitles, pickup and garage
  text); the HUD comes back in the F view, where Tommy is on foot.
- **The video feed**: the goggles' picture as libfpv draws it, with the
  fisheye, analog noise and breakup as the signal weakens behind buildings,
  and the camera's own resolution and aspect (F8 > Camera).
- **Wind**: the weather's wind (stronger in rain and storms), shelter behind
  buildings, helicopter downwash and explosion blasts.
- **Damage**: water (the drone sinks in, its props drown), fire, explosions,
  helicopter rotors and bullets break props. Peds and police shoot at the
  drone itself.
- **F: back to Tommy**: the view goes back to Tommy, who walks and drives
  while the drone stays in the air, flown by your radio; F7 goes back to it.
  You hear the drone from where Tommy stands.
- **Sound reactions** in the game's own sounds: a menu click on launch, the
  back sound on recall, a tick on a camera switch, the error buzz when
  something can't be done, and a collision sound on impacts from 3 m/s.
- **Move Tommy here**: ends the flight with Tommy (and his vehicle) under
  the drone, facing the way it faced.
- **Replays**: F8 > Replay plays your flights back, through the goggles, the
  chase and line of sight views or a free camera, while the city holds still.

## Controls

| Key | Action |
|---|---|
| F7 | Launch the drone / end the flight (from the F view: back to the drone) |
| F | Back to Tommy, the drone left flying in the world |
| F8 | Settings overlay (radio setup, rates, OSD, camera, fisheye strength) |
| C | Cycle cameras: FPV, chase, line of sight |
| R | Respawn the drone at its launch point, repaired |
| Y | Move Tommy here (also a button in F8 > Fly) |

Without a radio, the keyboard works as a fallback. Enter arms, W/S is
throttle, A/D is yaw, and the arrow keys are pitch and roll. A gamepad works
too.

## Requirements

- A Mac with Apple Silicon (M1 or later).
- GTA Vice City for macOS (reVC), normally at
  `/Applications/GTA Vice City.app`. Its `Contents/MacOS` holds a `reVC`
  launcher script and the `macosx-arm64-librw_gl3_glfw-oal` executable.
  The plugin checks the game's memory layout at startup; with another reVC
  build it logs the mismatch and stays off.

Works next to [Hammerill Trainer](https://github.com/hammerill/HammerillTrainer-III-VC-SA-macOS):
both installers write a launcher that loads every installed plugin.

## Installing

Players: see [docs/INSTALL.md](docs/INSTALL.md), which is also the text of
every release. Every push to main publishes one, built by
`.github/workflows/release.yml` with the latest libfpv: `libfpv-reVC.zip`
for the Mac and `libfpv-VC.zip` for the PC, from the same libfpv commit. Run
it by hand from the Actions tab to pick up a new libfpv.
Before publishing it checks that libfpv exports every function the mod
loads (`tools/check_libfpv.cpp` on the Mac, the DLL's export table on the PC).

The Mac release:

| File | What it is |
|---|---|
| `install.sh` | Copies the plugin into the app and edits its launcher |
| `uninstall.sh` | Undoes `install.sh` |
| `libfpv-reVC.dylib` | The plugin |
| `libfpv.dylib` | libfpv, arm64 build |
| `libfpv.LICENSE.txt` | libfpv's license (GPL-3.0-or-later) |

The installer puts the dylibs in `GTA Vice City.app/Contents/Frameworks/`
and rewrites `Contents/MacOS/reVC` to load them through
`DYLD_INSERT_LIBRARIES` (the original is kept as `reVC.fpv-backup`).
Settings, radio mappings and Betaflight EEPROMs go in libfpv's shared
folder, `~/Library/Application Support/libfpv/`, so they follow you to
other libfpv games (`LIBFPV_DATA_DIR` moves it). The first run copies
what older versions kept in `Contents/Resources/fpv-data/`. The log is
`Contents/Resources/libfpv/libfpv-reVC.log`. (The plugin was `reVC-fpv.dylib`
before; the installer removes that one.)

## Building

CMake 3.24 or newer and the Xcode command line tools.

```sh
./build.sh     # builds libfpv (~/Projects/libfpv/build/mac) and the plugin (build/)
./deploy.sh    # builds, installs both into the game and checks the copies
./package.sh   # the release ZIP, as CI makes it (dist/libfpv-reVC.zip)
```

`LIBFPV_DIR` picks another libfpv checkout and `LIBFPV_BUILD` another build
of it; each script's header lists its variables. The scripts refuse a libfpv
build that isn't the checkout's version, so the plugin and libfpv always
match. Restart the game after `./deploy.sh`: the dylibs are loaded once, at
launch.
The build doesn't need the game: it links against a GLFW stub with the
game's install name (`cmake/glfw_stub.c`).

## How it works

The game is ad-hoc signed without the hardened runtime, so the launcher's
`DYLD_INSERT_LIBRARIES` can load the plugin, and reVC exports its symbols,
so game functions are found by name. Every struct offset is in
`src/vc_offsets.h` and re-checked against the game's own instructions at
startup (`src/mac/vc_mac.cpp`). The game logic in `src/` is shared with the
PC version; `src/mac/` is the macOS layer.

- **Detours.** A few function entries (`CGame::Process`, `CCamera::Process`,
  `RenderScene`, the HUD, the streaming queries) are redirected by arm64
  detours (`src/mac/hook.cpp`), installed from the plugin's constructor before
  the game starts any thread. Prologues with `adr`/`adrp` are relocated;
  any other PC-relative instruction makes the hook refuse and log.
- **GLFW.** dyld interposing on the GLFW functions the game imports: keys
  and mouse go to libfpv's overlay and keyboard fallback first, and
  `glfwSwapBuffers` draws the frame's extras.
- **Camera.** At the end of `CCamera::Process` the plugin steps libfpv and
  writes `TheCamera`'s matrix and the RenderWare camera, so the whole frame,
  culling included, uses the drone's camera with full roll. The FOV is
  calibrated from the RenderWare view window and widened for the fisheye to
  the real aspect; the near plane is pulled in front of the closest
  geometry.
- **World.** `CWorld::ProcessLineOfSight` for collision, with the pose of
  hit cars, peds and objects so a perched quad rides along, rough-ground and
  car-paint friction, and water left out (the drone goes in, is held back
  and its props drown); streaming and population follow the drone through
  `FindPlayerCentreOfWorld` and `CColStore::LoadCollision` (with Tommy's
  spot kept loaded as well; the other way round in the F view).
- **Damage.** Water, fires (`gFireManager`), explosions, helicopter rotors,
  and every instant-hit bullet (`CWeapon::DoBulletImpact`) through the
  props or the body; peds aiming at Tommy while he stands in are aiming at
  the drone.
- **Wind.** `CWeather::Wind` as a sea breeze from the east, helicopters'
  downwash and explosions' blasts, with libfpv's shelter behind buildings.
- **Drawing.** The FPV view is libfpv's video feed
  (`docs/renderers/fpv_video_gl3.h`: fisheye, analog noise, the camera's
  resolution and aspect, the OSD in the signal) over a copy of the frame;
  the overlay uses `fpv_render_gl3.h`. The drone model is drawn with the
  engine's Im3D right after `RenderScene`, tinted with the time of day's
  light.
- **Audio.** A CoreAudio output unit plays `fpv_audio_read`. While libfpv
  hears the drone from the pilot, the game's own sounds are too:
  `TheCamera`'s matrix is swapped for the pilot's head around
  `cAudioManager::Service`.

`MODLOG.md` is the development journal.

## The PC version

The PC version of GTA Vice City, **1.0** (`gta-vc.exe`; other versions are
refused, and the log says so; with newer exes the game can also fail to
start), with [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader)
installed as `d3d8.dll`, [Mod Loader](https://github.com/thelink2012/modloader)
and SkyGFX (see [docs/INSTALL.md](docs/INSTALL.md) for which of its files to
copy). Its files go in `modloader\libfpv\`:

| File | What it is |
|---|---|
| `libfpv-VC.asi` | The loader: hooks the game loop and the game window, and reloads the core when it changes |
| `libfpv-VC.core.dll` | The mod itself |
| `libfpv.dll` | libfpv, 32-bit Windows build |

The mod draws with Direct3D 9, through the Direct3D 9 RenderWare driver
that SkyGFX installs (`rwd3d9.dll` in
the game folder, together with `skygfx.asi`, `skygfx.ini` and the `neo`
folder; SkyGFX's own `d3d8.dll` would replace the ASI loader, so it is left
out). With the game's own Direct3D 8 renderer the drone flies,
but there is no lens, OSD or F8 overlay (the log says so). The video feed's
shaders need `d3dcompiler_47.dll`, which Windows 10 and 11 have; without it
the FPV view falls back to a plain lens and OSD.

The log is `modloader\libfpv\libfpv-VC.log`; settings go in libfpv's
shared folder, as on the Mac.

Building, from Linux or WSL with MinGW-w64 (`i686-w64-mingw32-g++-posix`):

```sh
./build.sh --win     # libfpv (~/Projects/libfpv/build/win32) and the mod (build/win32)
# builds, then copies both into the game's modloader folder and checks them
GAME="/mnt/d/Games/Grand Theft Auto - Vice City" ./deploy-win.sh
./package.sh --win   # the release ZIP (dist/libfpv-VC.zip)
```

A running game reloads a new `libfpv-VC.core.dll` within a second. The
loader and `libfpv.dll` it holds are moved aside into `libfpv-old/` in the
game folder and replaced; the next start loads the new ones.

How it differs from the Mac:

- **Addresses.** `gta-vc.exe` exports nothing: every function and global is
  a fixed address of 1.0 (`src/win/vc_win.cpp`), found in its disassembly.
  The struct offsets are re-checked against the instructions that use them;
  a difference is logged (another mod may have patched one).
- **Hooks** (`src/win/core.cpp`): mostly the game's own calls redirected,
  each checked to call what it should and chained to another mod's hook when
  one got there first; CPlayerPed's `ProcessControl` vtable slot; and
  byte-checked detours where a function has many callers (`FindPlayerCoors`,
  the centre-of-world queries, `CColStore::LoadCollision`,
  `CPed::InflictDamage`).
- **Input.** The keyboard reaches the game as window messages: the loader
  subclasses the game's window, and the keys go to libfpv and the mod first
  (and not to the game while the overlay types). The mouse comes through
  DirectInput into `CPad`: while the overlay is open its movement moves the
  overlay's cursor and the game sees none of it.
- **Drawing.** `src/win/render.cpp` draws the video feed
  (`docs/renderers/fpv_video_d3d9.h`) and the overlay before the frame's
  `RwCameraEndUpdate`. The drone model is the same Im3D code as on the Mac.
- **Audio.** A waveOut thread plays `fpv_audio_read`.

## Testing without hands

In `Contents/Resources/libfpv/` (on the PC: `modloader\libfpv\`, and
screenshots are `.bmp`): `autotest.txt` starts a scripted flight
(launch, arm, climb, forward, a screenshot per camera, land) once a game is
loaded, or, reading `replay`, plays the last flight in every view; `shot.txt` saves the next frame to `shots/<time>.ppm`; `keys.txt`
presses keys (`down enter wait f7`...). Each file is deleted once used.

## Credits

- [libfpv](https://github.com/hammerill/libfpv): the drone, Betaflight
  (through SimITL), OSD, overlay and sound.
- [re3/reVC](https://github.com/halpz/re3) as the reference for the game's
  code and layouts.
- The quad model is procedural, made for this mod (`src/model.cpp`).
- Written with Claude (Anthropic).

## License

GPL-3.0-or-later, the same as libfpv (which embeds Betaflight). See
[LICENSE](LICENSE).
