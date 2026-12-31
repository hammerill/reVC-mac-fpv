# reVC-fpv — MODLOG

Development journal. Historical: when it disagrees with libfpv's
docs/INTEGRATION.md or libfpv.h, those win.

## Goal (user request, 2026-10-28)
libfpv integration for reVC-mac (GTA Vice City recompiled for macOS arm64,
`/Applications/GTA Vice City.app`), architecture like ~/Projects/gtasa-fpv,
standalone (nothing else to install), install style like the Hammerill
Trainer's macOS port (~/Projects/GrinchTrainer-III-VC-SA/macos).
- Kamikaze: supported in code, NOT mentioned in README/INSTALL, NOT in CI.
  Local builds use it (`-DREVC_FPV_KAMIKAZE=ON` + libfpv build/mac-kamikaze).
- CI/CD: .github/workflows/release.yml publishes a release on every push to
  main (libfpv docs/PUBLISHING.md; user request 2026-10-29), plus by hand.
  Never commit/push unless told.

## Environment
- M1, macOS 26.6. Game exe `Contents/MacOS/macosx-arm64-librw_gl3_glfw-oal`
  (ad-hoc signed, no hardened runtime, exports symbols). Launcher script
  `Contents/MacOS/reVC` cd's to Resources and execs the exe.
- reVC source reference: ~/Projects/re3 (branch miami). librw not vendored.
- Disassembly dump + symbol list + `word.py` (reads instruction words) in the
  session scratchpad (regenerate: `nm exe > syms.txt`, `otool -tV exe > dis.txt`).
- libfpv: ~/Projects/libfpv, builds build/mac and build/mac-kamikaze
  (rebuilt today: `cmake --build build/mac-kamikaze --target fpv`).

## Key findings
- Runtime code patching WORKS: mach_vm_protect(RW|VM_PROT_COPY) on the
  game's text page, write, back to RX, icache flush. MAP_JIT memory works
  without entitlements. (First test "crash" was me overwriting an adjacent fn.)
  Patch only while no other thread runs → all detours installed in the
  plugin constructor.
- Prologues may start with adrp (FindPlayerCentreOfWorld, RenderScene):
  hook.cpp relocates adr/adrp, refuses other PC-relative instrs.
- Offsets (verified in vc.cpp kChecks): CPad::DisablePlayerControls u16
  +0xF0 (Pads[0]); CPed health +0x44C, m_fRotationCur +0x46C, Dest +0x470;
  entity matrix +0x08 (pos +0x38); entity type low 3 bits of +0x60;
  CPlaceable::SetHeading takes the CMatrix (entity+8); Scene.camera = Scene[1];
  TheCamera.m_matrix = TheCamera+8; Im3DVertex 24 bytes (pos, rgba@0xc, u@0x10).
- RW state values (from Render2dStuff disasm): ZTEST 6, ZWRITE 8, SRCBLEND
  10, DESTBLEND 11, VERTEXALPHA 12, FOG 14, CULL 20; BLENDSRCALPHA 5,
  INVSRCALPHA 6, CULLNONE 1; TRILIST 3; Im3D flags 0x18 = XYZ|RGBA.
- Enums: frontend sounds 195 highlight / 196 select / 197 back / 198 fail;
  WEAPONTYPE_RAMMEDBYCAR 39; PEDPIECE_TORSO 0; EXPLOSION_GRENADE 0;
  SURFACE_PLASTIC 24; CReplay::Mode 1 = playback.
- Streaming: map models stream around TheCamera (so our camera does it);
  collision via CColStore::LoadCollision(FindPlayerCoors) → hooked: drone
  pos + AddCollisionNeededAtPosn(original) as 2nd point (VC's RC-toy trick);
  population via FindPlayerCentreOfWorld(_NoSniperShift) → drone pos.
- (superseded 21:20, stand-in ported) Design choice vs gtasa: Tommy stays at his spot (controls disabled via our
  pad bit 0x8000) as the visible pilot; no "world treats drone as player"
  body stand-in (simpler, satisfies the "pilot stays visible" requirement).
- FOV: CDraw::SetFOV takes 4:3 hfov; vertical = scale*tan(f/2), scale learned
  from RwCameraGetViewWindow each frame (default 0.75).
- The game stops rendering when its window is unfocused: `open "/Applications/GTA Vice City.app"`
  refocuses it. osascript keystrokes are NOT permitted on this machine.

## Code layout (src/)
plugin.cpp (GLFW interposing + detours + constructor, keys.txt test aid),
hook.cpp (arm64 detours), vc.cpp/h (symbols, offsets, checks), fpvapi
(dlopen libfpv from Frameworks), drone.cpp (session, camera, kamikaze
ending under #if LIBFPV_KAMIKAZE), input.cpp (GLFW keys→libfpv, mod keys
F7/C/R/Y, filtering what the game sees), render.cpp (GL3 lens/noise/static
post-process, OSD+overlay via libfpv docs/renderers/fpv_render_gl3.h,
shot.txt screenshots as PPM), model.cpp (procedural quad via engine Im3D
after RenderScene), world.cpp (CWorld::ProcessLineOfSight raycast), view.cpp (sky + sector scan
for any camera orientation), standin.cpp + pilot.cpp (as gtasa-fpv),
effects.cpp, sfx.cpp, audio.cpp (CoreAudio AudioUnit), kamikaze.cpp
(only with REVC_FPV_KAMIKAZE), autotest.cpp.
Build: CMakeLists.txt links a GLFW stub (cmake/glfw_stub.c) with the game's
install name `@loader_path/../Frameworks/libglfw.3.dylib` → CI needs no game.
install.sh / uninstall.sh: copy reVC-fpv.dylib + libfpv.dylib (+license) to
Contents/Frameworks, generic launcher loading every present plugin
(reVC-fpv + HammerillTrainerVC), backup reVC.fpv-backup. deploy.sh = dev loop.
Data: Contents/Resources/fpv-data; log Contents/Resources/reVC-fpv.log.

## Fixes 2026-10-28 ~13:35
- FROZEN SCREEN (not the screen lock, I was wrong): librw uses VAOs but
  uploads Im2D/Im3D with glBufferData(GL_ARRAY_BUFFER) without rebinding,
  trusting its VBO stays bound (ARRAY_BUFFER is not VAO state). fpv_gl3
  left its VBO bound (and init left VAO 0) -> every engine 2D/3D batch drew
  stale vertices, postfx re-presented an old frame forever, even after the
  drone. render::frame now saves/restores ARRAY_BUFFER, VAO, (UN)PACK_ALIGNMENT.
- SKY SPLIT/TILT: TheCamera's CMatrix is at +0x00, not +0x08: CPlaceable has
  no vtable in reVC (entities are +8 because CEntity adds one). We were
  writing it shifted, so CClouds::RenderBackground's roll (Up x Forward at
  TheCamera+0x20/+0x10) and the other TheCamera-derived values were garbage;
  the image was right only because we also write the RW frame. Fixed
  off::CameraMatrix, new kCheck on RenderBackground+0x58.
- "No ground" in tests was the save: Tommy starts in the mansion INTERIOR
  (CGame::currArea != 0), so only all-area LODs drew. autotest.txt "at x y z"
  now teleports Tommy, sets currArea 0 + RemoveBuildingsNotInArea(0)
  (SET_AREA_VISIBLE 0), waits 3 s. Outdoor spot: at 262.0 -1270.0 11.0.
- Verified outdoors: FPV/chase/LOS, fisheye, OSD, model, game normal after.
- Test aid: wait ~35 s after launch before keys, else the key sequence can
  walk into Quit Game (game exited once that way, no crash).

## Fixes 2026-10-28 ~21:20 (user's first test report)
- CORONAS / PICKUP GLOWS THROUGH WALLS: CCamera::Process copies the RW near
  plane (~0.9) into CDraw::ms_fNearClipZ before our hook sets ours
  (0.02-0.2). CSprite::CalcScreenZ maps depth with CDraw's near: sprites came
  out nearer than they are (a corona 10 m away depth-tested as ~2 m). Fix:
  apply_shot writes ms_fNearClipZ too.
- SKY GREY / WRONG WHEN ROLLED OR INVERTED: CClouds::RenderBackground and
  RenderHorizon draw screen-space bands above/below the horizon line with
  roll = acos (only +-90 deg), and UseDarkBackground paints flat grey (50) when
  forward.z < -0.9. In flight both are replaced (src/view.cpp): a 16x12 grid
  of DrawAnyRect coloured by each screen point's view-ray elevation (same
  colours/extents as the game: gradient over tan(elev) 0..0.5, fog to
  128*ambient below over 48/448). ms_cameraRoll set with atan2 for the clouds.
- GROUND / OBJECTS MISSING AT SOME ANGLES: CRenderer::ScanWorld picks sectors
  from a 2D triangle (camera + two far corners, top or bottom pair by at.z):
  a sliver when rolled, half the view when looking down. ScanSectorPoly is
  detoured (only inside ScanWorld): the hull of the camera + the 4 frustum
  corners at the same depth (LOD corners * 0.2 for the priority scan,
  LOD_DISTANCE = 300 * TheCamera+0xF8). The rasterizer wants CCW (checked
  against the game's own triangle orientation).
- STREAMING "BUGGED FAR AWAY": LoadCollision(drone) + second point Tommy
  keeps Tommy's boxes shrunk by 119 m, but CStreaming::Update then calls
  EnsureCollisionIsInMemory(FindPlayerCoors()) with 110 m: with Tommy 110-119 m
  from a box edge (and the drone outside it) the box was removed and
  synchronously reloaded (LOADCOL + CTimer::Suspend) every frame. Depends on
  where Tommy stands, hence "stopped after moving Tommy". Now FindPlayerCoors
  is the drone once the stand-in is on.
- STAND-IN + PILOT POSE (ported from gtasa-fpv standin.cpp / pilot.cpp, the
  earlier "no stand-in" design choice is dropped): beyond 6 m (back under
  3 m) Tommy goes with the drone hidden, collision-less, ProcessControl
  skipped (speeds zeroed), InflictDamage ignored. So pickups (player ped
  position within ~1.3 m), script door triggers (interiors), police, peds see
  him there. Thresholds low because VC's doors are script locates and he often
  launches next to one. Going home restores CGame::currArea (as
  SET_AREA_VISIBLE + RemoveBuildingsNotInArea) if the drone went through a
  door; Move Tommy here keeps the drone's area. Render swap: home + visible
  from ScanWorld's start (ConstructRenderList's prologue has a bl) to the end
  of RenderEffects. Pose: ANIM_STD_IDLE_CAM (7, partial+looped, ped.ifp),
  blended every step; released with blendDelta -4 + DELETEFADEDOUT. Radio:
  model.cpp, from the hand/finger/neck/head bones (VC ids 24/25/34/35/4/5).
  Wanted level doesn't decay while he stands in (CWanted::Update is in the
  frozen ProcessControl), as in gtasa-fpv.
- New offsets (all kChecks): RsGlobal.width +8, TheCamera LOD mult +0xF8,
  entity m_rwObject +0x58, flags bits from +0x60 (bUsesCollision 8, bIsVisible
  18, bOffscreen 42), CPhysical move/turn speed +0x84/+0x90, anim association
  blendDelta +0x2C, flags +0x3E.
- KAMIKAZE SWITCH SETUP (libfpv overlay, not this mod): after the Radio tab's
  wizard reaches Done it stays active until "Finish" (closing F8 keeps it), so
  the Kamikaze tab only said "A radio is being set up... Go there". Fixed in
  libfpv src/overlay/overlay.cpp: a finished, saved wizard of the other kind
  is dismissed when the tab opens (both directions). Uncommitted in libfpv.
- Verified: build, startup log (all 21 detours in, all offset checks pass).
  NOT verified in flight yet (game window needs focus): sky, scan, pose,
  radio placement, stand-in, interiors.

## libfpv 1.1.3 integration update (2026-11-26)
User request: bring the integration up to libfpv's current docs/INTEGRATION.md.
- Labelled libfpv: plugin libfpv-reVC.dylib (was reVC-fpv.dylib, removed by
  install.sh/uninstall.sh), mod folder Contents/Resources/libfpv (log
  libfpv-reVC.log, autotest/shot/keys triggers, shots/), release zip
  libfpv-reVC.zip. Launcher MARK string kept so old launchers are recognised.
- About tab: host_name/host_build/host_url; cmake/build_info.cmake writes
  REVC_FPV_BUILD (version + commit + dirty) on every build; CI sets
  REVC_FPV_VERSION=build-<run>.
- Video feed: FPV_INIT_VIDEO_FEED + docs/renderers/fpv_video_gl3.h over a copy
  of the back buffer (it draws the OSD too). Old shader kept only for the
  kamikaze lost-signal static when the feed's noise is off. lens_fov uses
  picture_aspect with the resolution effect (as gtasa-fpv).
- F pilot view (gtasa-fpv's design): drone left flying, flight keys go to
  Tommy and libfpv sees them released, F held -> controls held until release,
  fpv_set_view everywhere, fpv_audio_set_listener from TheCamera, streaming /
  population around Tommy (drone collision as 2nd point), HUD back, respawn
  in front of Tommy after the F view. Pose only with FPV_DRONE_RADIO_ACTIVE
  and the player's F8 > Fly > Pilot choice; pilot position = feet (z - 1 m).
- fpv_pilot_set_support(STAND_IN|POSE, 6, 3); standin reads the distances,
  ends when turned off, ignores stale frames for 30 frames after R.
  Spine (CPedIK PED_MID, m_pedIK +0x2C0) put on the drone, bones rebuilt
  after each render swap (pilot.cpp) and after each placement.
- Ear: TheCamera's matrix swapped for frame.los_camera around
  cAudioManager::Service while FPV_DRONE_HEARD_FROM_PILOT (cDMAudio::Service
  is 3 instructions, too short to detour).
- Wind: CWeather::Wind (Windyness 0.25 sunny .. 2 hurricane) x 11 m/s, floor
  0.5, direction fixed towards the west (VC's wind has no direction);
  ENCLOSED when currArea != 0; rotor sources from the vehicle pool (CHeli
  vtable, or CAutomobile with handling flag 0x20000; rotor = m_aWheelSpeed[1]
  +0x5F0, full at 0.15; mass +0xD0, <50 kg = RC); blasts from gaExplosion.
- FIX (user test): helicopter downwash 100x too violent. CHeli (police/news)
  sets m_fMass = 1e8 so nothing pushes it: ~2 km/s at the disc. Now
  vc::heli_lift_mass: CHeli 4500 kg (POLMAV), RC (handling mass <= 150 kg,
  the Goblin says 100) 3 kg, others m_fMass capped at 10 t (Hunter). A
  hovering Maverick gives ~11 m/s at the disc, as gtasa-fpv.
- Damage (damage.cpp): water via CWaterLevel::GetWaterLevel (drag k=6 push +
  1/s per prop, entry/exit logged), SURFACE_WATER (19) hits skipped in the
  raycast, fires (gFireManager+8, 0x38 each), explosions (0x40 each, radius
  +0x10, active = m_nIteration +0x2C), heli rotor discs, DoBulletImpact
  detour (props, body -> kamikaze detonate or all props, shots at Tommy's
  spine re-aimed onto the drone), InflictDamage on the stand-in -> props
  (damage/100 on all four).
- Raycast: fpv_world_set_raycast_callback_ex with FPV_RAYCAST_HIT_POSE for
  peds/vehicles/objects; materials 1 rough (0.6) / 2 car paint (0.5).
- No game UI: HUD hidden in drone views, all text hidden in the FPV view.
- New offsets are all in kChecks (vc.cpp).
- Not done: flying from a car still uses the light stand-in (queries only);
  the full "get out, stand in on foot, draw seated" of the guide is not
  ported. Verified: builds, check_libfpv passes. Not verified in game yet.

## Shared data folder (2026-10-29)
- libfpv's data_dir is now fpv_shared_data_dir() (~/Library/Application
  Support/libfpv, LIBFPV_DATA_DIR overrides), so the radio setup and tune
  follow the pilot between libfpv games. Fallback: the bundle's fpv-data.
- Migration in fpvapi.cpp: if the shared folder doesn't exist yet, the old
  Contents/Resources/fpv-data is copied into it (not shots/; old folder kept).
  If another game created it first, its setup wins and nothing is copied.
- The mod's own test triggers (autotest.txt, shot.txt, keys.txt) and shots/
  stay in Contents/Resources/fpv-data (paths::data_dir()).
- Verified with a harness (fake bundle, LIBFPV_DATA_DIR in scratch): copied
  once, shots skipped, second run left the shared folder alone. Not run in game.

## Status (2026-10-28 ~13:15)
- Save "Rub Out" loads (Load game > slot 1 > down enter = yes). Tommy in the
  mansion (interior, -378.5 -587.1 24.3).
- Autotest ran end to end from the log: launch with ground hit, arm, climb,
  ceiling impact (4 motor contacts + impact sfx), cameras FPV/chase/LOS
  (FOV 113.8/75/50, model 212 tris), end. Hammerill Trainer was loaded too
  (its swap hook chains into ours): coexistence works at load level.
- (superseded, see Fixes) the Mac's screen locked during the test
  (`lsappinfo front` = loginwindow, CGSSessionScreenIsLocked=1). While
  locked the game's frames don't reach the screen and our post pass
  re-distorts the stale back buffer (nested OSD copies). Not a plugin bug
  as far as known; re-check once unlocked. `screencapture -x` works on this
  machine (shows the real screen), handy to cross-check shot.txt.
- Written: README.md (no kamikaze), docs/INSTALL.md, LICENSE (GPL-3),
  .github/workflows/release.yml (workflow_dispatch only, macos-14). The CI
  steps were simulated locally (clean non-kamikaze build, zip layout OK,
  both dylibs arm64). Repo name assumed hammerill/reVC-mac-fpv in links.

## Next steps
1. With the screen unlocked: launch the drone OUTDOORS (walk out of the
   mansion, or Y after flying out) and check visually: FPV image, fisheye,
   OSD, chase/LOS model, overlay (F8), cursor, Esc while overlay open.
   If the nested-OSD image persists while unlocked, suspect GL state that
   librw caches (GL_ARRAY_BUFFER, UNPACK_ALIGNMENT left by fpv_gl3).
2. Move Tommy here (Y), respawn (R), kamikaze detonation + endings.
3. Verify ped heading write in move_here and ApplyMoveForce/InflictDamage.
4. Report to user; don't commit unless asked.

## PC version support (2026-12-11)
User request: "add support for" the normal PC version of GTA Vice City
(installed at D:\Games\Grand Theft Auto - Vice City), in this same repo next
to the Mac one; do as much as possible without launching the game.
- Game: gta-vc.exe 1.0 (entry 0x667BF0, `*(u32*)0x667BF0 == 0x53E58955`,
  plugin-sdk's check). Heavily modded install: Ultimate ASI Loader
  (dinput8.dll), modloader, CLEO, SilentPatch, SkyGFX (+ aap's rwd3d9.dll:
  RenderWare on D3D9, exports RwD3D9GetCurrentD3DDevice), d3d8to9,
  WidescreenFix, VCPS2Cam, FramerateVigilante, limit adjuster...
- Layout: src/ = shared game logic; src/mac/ (plugin, hook, GL render,
  CoreAudio, paths, log, vc_mac.cpp = dlsym init + checks); src/win/
  (loader.cpp = libfpv-VC.asi, core.cpp = libfpv-VC.core.dll hooks,
  input_win.cpp, render.cpp + video.cpp from gtasa-fpv, audio.cpp waveOut,
  patch.cpp, vc_win.cpp/h = addresses, call sites, byte checks).
  src/vc.cpp = shared accessors over src/vc_offsets.h (per platform).
  src/keys.h = GLFW key codes (GLFW itself on Apple).
- Calling conventions: VC_THISCALL (__thiscall on Win32) on member function
  pointers in vc::Api; FindPlayerCoors returns CVector through a hidden
  pointer the caller pops (VC_AGGREGATE_RETURN = callee_pop_aggregate_return(0);
  checked in the built core: `ret`, not `ret 4`).
- RW getters (RwCameraGetFrame/ViewWindow/FarClipPlane, RwFrameGetMatrix,
  RwMatrixGet*, RwMatrixUpdate) are macros in RW 3: implemented in
  vc_win.cpp (camera frame +4, viewWindow +0x68, near +0x80, far +0x84;
  frame modelling matrix +0x10; matrix flags at +0xC).
- PC offsets (all checked in the exe): TheCamera matrix +0 (CCamera has no
  vtable; CPlaceable is a CMatrix of 0x48), entity matrix +4, m_rwObject
  +0x4C, type/flags +0x50 (bOffscreen byte 0x55 bit 2 = bit 42, same as Mac),
  ped health +0x354, m_fRotationCur +0x374 / Dest +0x378, m_pedIK +0x210,
  move speed +0x70, turn +0x7C, mass +0xB8, pHandling +0x120 (flags +0xCC,
  heli 0x20000), CAutomobile m_aWheelSpeed[1] +0x4F4, vehicle pool entry
  0x5DC (pool flags +4, size +8), anim blendDelta +0x1C / flags +0x2E,
  pad DisablePlayerControls +0xF0, RsGlobal width +0xC, ps +0x1C (HWND).
  Fires gFireManager+4, 0x30 each (40); explosions gaExplosion 0x780C88,
  0x38 each (48), iteration +0x24. Teleport is vtable slot 11 (Mac 12).
  PC ScanWorld has no LOD multiplier (lod_distance() = 300).
- Hooks: loader redirects Idle->CGame::Process (0x4A5DA0) and
  FrontendIdle->CPad::UpdatePads (0x4A5C7E), subclasses the window
  (RsGlobal.ps->window) and forwards messages to the core. Core: call sites
  in vc_win.h (camera, audio service, RenderScene, RenderEffects, clouds,
  horizon, ScanWorld + its two ScanSectorPoly calls, Render2dStuff's HUD
  and text, DrawAfterFade, both RwCameraEndUpdate, DoBulletImpact x2,
  UpdatePads->UpdateMouse); CPlayerPed vtable slot 8; detours on
  FindPlayerCoors, FindPlayerCentreOfWorld(+NoSniperShift),
  CColStore::LoadCollision, CPed::InflictDamage (returns bool, ret 14h).
- Offset checks are warnings on Windows (the exe version is checked; other
  mods such as FramerateVigilante may patch checked instructions).
- Input: keys from WM_KEYDOWN/UP (letters/digits by scancode = US position),
  WM_CHAR to the overlay; mouse from CPad::NewMouseControllerState after
  UpdateMouse (raw deltas: undo MousePointerStateHelper's invert flags at
  0xA10A4C/D outside the menu), then emptied while the overlay has input.
- Device reset: TestCooperativeLevel each tick before rendering; textures
  released when lost.
- Build: cmake/mingw-w64-i686.cmake; local kamikaze build in
  build/win32-kamikaze with libfpv build/win32-kamikaze; ./deploy-win.sh
  copies to modloader/libfpv (and refuses a libfpv.dll older than the
  checkout's libfpv.h).
- CI (2026-12-11, user request): release.yml builds macOS (macos-26) and
  Windows (ubuntu + MinGW i686) from one libfpv commit and publishes
  libfpv-reVC.zip + libfpv-VC.zip (libfpv/ folder for modloader) in one
  release. Non-kamikaze.
- User tested the PC build in the game (2026-12-11): all works.

### First in-game checklist (done by the user, all fine) the log
(modloader/libfpv/libfpv-VC.log) shows "game loop and menu loop hooked",
"hooks: ..." all 1 and no "unexpected bytes"; F8 opens the overlay with a
working cursor; F7 flight, FPV view/lens/OSD, chase model, Esc handling,
alt-tab (device reset), F view, Y, R, the stand-in, sky with roll.

## Flying in cutscenes (2026-12-13)
User request: F7 in a cutscene already flies; (1) hide the black bars,
(2) better launch points (interior cutscenes spawned at Tommy, far away;
the Docks heli meeting was fine), (3) recall the drone when the game moves
to the next scene instead of letting it struggle to load with the drone up.
- CCutsceneMgr::ms_running: PC 0xA10AB2 (CGame::Process tests it before
  CTheCarGenerators::Process 0x5A6C80); ms_cutsceneProcessing 0xA10B63.
  Mac: `_ZN12CCutsceneMgr10ms_runningE`, resolved optionally (dlsym, not R)
  like DrawBordersForWideScreen and LoadSceneCollision: a build without
  them still flies, logged as "bars"/"cutscenes" in the hooks line.
- Bars: PC call site Render2dStuff 0x4A61EE -> CCamera::DrawBordersForWideScreen
  0x46FC1C (thiscall, TheCamera); Mac detour by symbol. Skipped while
  drone::camera_on() (the pilot view shows them again).
- Launch point (drone.cpp place_scene_spawn): Tommy's usual point if the
  cutscene camera (TheCamera's matrix at tick time) is < 30 m away and sees
  it; else 3 m along the camera's forward (stopped 0.5 m before a hit),
  dropped onto the ground (50 m probe), heading = the camera's. Ground
  missed: CStreaming::LoadSceneCollision there at once (PC 0x40AF30) with
  Tommy as the col second point, then probe again.
- In a cutscene flight the pilot (home, LOS, links) stands under the camera
  (g_scene_pilot; drone::pilot_position stays Tommy for the collision hook's
  second point); no stand-in, no pilot pose, no Move Tommy here; R respawns
  at the launch point even after the pilot view.
- Recall: tick() stops the drone (as F7) when cutscene_running() differs
  from what it was at launch: a cutscene ending, or one starting mid-flight.
- Built + deployed (win32-kamikaze, libfpv rebuilt to 1.7.3). Not tested
  in game yet; Mac not built here.

### Cutscene test 1 (user, same day): drone under the ground in 3/3 scenes
- Log: Tommy 460-850 m from the cutscene camera in all of them (scripts put
  him elsewhere), so the camera branch ran each time, Docks too. Impacts on
  the floor from below (n 0 0 -1 at 11.03 while the drone sat at 9.83).
- Cause 1: until the first frame, drone_position() was false, so the
  collision hook streamed around Tommy and dropped the scene's col. Now it
  returns g_spawn_pos before the first frame.
- Cause 2: the ground probe ran before the scene's col was in and went
  through the floor to something under it. LoadSceneCollision now always
  runs at the cutscene launch point (one short hitch per cutscene launch).

## Recordings name (2026-12-13)
host_name (also <data_dir>/recordings/<host_name>) is "gtavc-fpv" on both
platforms (was "libfpv for Grand Theft Auto: Vice City" on Windows, "GTA
Vice City FPV (macOS)" on Mac). Same name because the flights are
interchangeable: no fpv_record_host_data, no level name, same map/units/
coords. Old flights stay in recordings/libfpv-for-Grand-Theft-Auto-Vice-City
(not moved: replays not reworked yet, user request).
- Then (user): host_name is the short name everywhere; the full title goes
  in a new fpv_global_config.host_title (added to libfpv after host_url,
  shown as the About tab's name, host_name under it as "Short name").
  host_title = "libfpv for Grand Theft Auto: Vice City" on both platforms.
  Needs a libfpv with host_title (CI builds libfpv main: libfpv first).

## libfpv 1.15.1 integration update (2026-12-31)
The last release (build 11, 2026-12-16) was built against libfpv 059e817
(1.9.1). Brought up to libfpv 1.15.1's libfpv.h and INTEGRATION.md:
- Kamikaze is runtime now (libfpv 1.13.0): one libfpv for every game, the
  feature off unless FPV_INIT_KAMIKAZE. REVC_FPV_KAMIKAZE only decides
  whether the mod asks for it (default ON with LIBFPV_KAMIKAZE_DEV, OFF in
  CI); kamikaze.cpp is always built, the kamikaze exports are optional (an
  older libfpv flies without). Gone: LIBFPV_KAMIKAZE, the "other kind of
  libfpv" refusal, build/mac-kamikaze. fpv_kamikaze_poll_detonation ->
  fpv_kamikaze_next_detonation. fpv_frame.channels is always 10.
- HD OSD: the D3D9 renderer asks for FPV_TEXTURE_OSD_FONT_HD once, has a 4th
  texture slot, draws id 2 nearest and the rest linear. The Mac uses
  fpv_render_gl3.h, which asks by itself. The link-warning line is one more
  draw list: both renderers draw every list.
- Ear: libfpv's listener every frame. Pilot view: the game camera. FPV and
  chase: Tommy's head (feet + 1.6 m) at his spot, facing his body or his
  vehicle, level (a cutscene flight: the scene pilot facing where the camera
  looked). The game's own listener (ear.cpp) goes there too when
  FPV_DRONE_HEARD_FROM_PILOT, no longer at los_camera; cleared in LOS.
- libfpv replays (F8 > Replay) never worked past the first launch: the
  "skip until sim_time is 50 ms past the launch" filter dropped them. Now:
  the filter is live-only; replay frames run no game logic (no knocks, car
  damage, prop damage, stand-in), impacts keep their sound; the world is
  held (CTimer::ms_fTimeScale 0: a hundredth of a step per frame; Windows
  address 0x97F264, not checked in game, range-checked before use); a
  replay started in the F view switches to the drone's view and back at the
  end; Y is refused on a replay frame; the free camera shows the drone;
  Tommy standing in stays held at the live drone. Not done: mouse look for
  the free camera (W A S D work), the ghost drone.
- FPV_DRONE_WAITING_FOR_GROUND: logged; collision already streams at
  frame.position (drone_position), and Tommy's spot is the second point.
- host_build: "build-<n> (commit)" from CI's REVC_FPV_BUILD_NUMBER, "dev
  (commit)" locally; no semantic version anywhere (project VERSION gone);
  FILEVERSION n,0,0,0.
- Scripts at the root: build.sh (builds libfpv --target fpv and the mod,
  refuses a libfpv build that isn't the checkout's version, split or dev
  runtime; check_libfpv on the Mac), deploy.sh / deploy-win.sh (build, copy,
  cmp; Windows moves held files to <game>/libfpv-old/, outside modloader),
  package.sh (release ZIPs as CI, kamikaze off, build/release). install.sh
  re-signs only an unsigned dylib, so the installed file is the built one.
- Texts: "a radio", not "your own radio".
- N/A here: mirrors/reflections (reVC has none), TAA, FPV_MATERIAL_CARRIES,
  split-build runtime dialog (whole builds on both platforms).

## Mission markers ignore the drone (2026-12-31)
User: a quad with the stand-in on starts a mission by being near its marker;
markers must be unreachable for it.
- The autotest in the "Rub Out" save had done it: the drone came down in the
  marker at -378.3 -579.8 24.5 (mansion) and the "cutscene started, drone
  recalled" at 14.5 s was that mission starting.
- main.scm: markers and interior doors are both LOCATE_PLAYER_* on the ped's
  position, but every on-foot mission start also asks CAN_PLAYER_START_MISSION
  (IsPedInControl || PED_DRIVING), the stadium's included; the launches
  without it need Tommy in a vehicle, and then he doesn't go along
  (standin's Queries mode). No door asks it.
- Fix (standin.cpp bar_missions): CPed::bIsInTheAir (flags bit 11: macOS
  +0x188, Windows +0x14C) set on Tommy every step he stands in, put back when
  it ends. Only while CTheScripts::IsPlayerOnAMission() is false (Windows
  0x44FE30, plugin-sdk): "stopped" objectives read the bit too. Clothes
  pickups ask the same question, so they wait for Tommy as well.
- Verified on the Mac: same save and flight, landed in the marker, nothing
  started, autotest done; Tommy himself put in the marker: mission started.
- autotest.txt "replay" (new): plays the last flight in FPV, chase, LOS and
  the free camera. Verified: started from the pilot view and back to it, world
  held (game clock +10 ms in 7 s), Y refused, live drone where it was.
- HD OSD verified (freestyler-hd-5): HD font, 16:9.
- CTimer::ms_fTimeScale 0x97F264 matches plugin-sdk. Windows still not
  compiled or run.
- Seen, not changed: dark shards in LOS (probably Tommy's head around the
  camera at his eyes); in chase, a drone against a ceiling isn't drawn
  (libfpv pulls the camera to 5 cm, the near plane is 20 cm).
- keys.txt menus: check the screen before each choice; a blind sequence
  ended in Delete Game (nothing deleted).
