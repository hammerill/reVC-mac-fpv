// Where the Windows build hooks gta-vc.exe 1.0: the call sites it redirects
// (each checked to call what it should, or chained to another mod's hook)
// and the functions it detours at their first bytes.
#pragma once

#include <d3d9.h>

#include <cstdint>

namespace vc {
namespace win {

struct CallSite {
    uintptr_t site;  // a `call rel32`
    uintptr_t fn;    // what it calls in the vanilla exe
};

// The loader's (loader.cpp)
constexpr CallSite kIdleGameProcess = {0x4A5DA0, 0x4A4410};       // Idle -> CGame::Process
constexpr CallSite kFrontendUpdatePads = {0x4A5C7E, 0x4AB6C0};    // FrontendIdle -> CPad::UpdatePads

// The core's (core.cpp)
constexpr CallSite kGameCameraProcess = {0x4A4608, 0x46C58C};     // CGame::Process -> CCamera::Process
constexpr CallSite kIdleAudioService = {0x4A5DAA, 0x5F9E50};      // Idle -> cDMAudio::Service
constexpr CallSite kIdleRenderScene = {0x4A604A, 0x4A6570};       // Idle -> RenderScene
constexpr CallSite kIdleRenderEffects = {0x4A604F, 0x4A6510};     // Idle -> RenderEffects
constexpr CallSite kIdleCloudsBackground = {0x4A5F1D, 0x53F650};  // Idle -> CClouds::RenderBackground
constexpr CallSite kIdleCloudsBackground2 = {0x4A600B, 0x53F650};
constexpr CallSite kSceneHorizon = {0x4A6575, 0x53F380};          // RenderScene -> CClouds::RenderHorizon
constexpr CallSite kRenderListScanWorld = {0x4CA3EE, 0x4C85E0};   // ConstructRenderList -> CRenderer::ScanWorld
constexpr CallSite kScanWorldPolyPriority = {0x4C8B08, 0x4C8FE0};  // ScanWorld -> ScanSectorPoly
constexpr CallSite kScanWorldPolyMain = {0x4C8C29, 0x4C8FE0};
constexpr CallSite kRender2dPickupText = {0x4A61DB, 0x43E5E0};    // Render2dStuff -> CPickups::RenderPickUpText
constexpr CallSite kRender2dBorders = {0x4A61EE, 0x46FC1C};       // -> CCamera::DrawBordersForWideScreen
constexpr CallSite kRender2dRadioName = {0x4A64B9, 0x5F9EE0};     // -> cMusicManager::DisplayRadioStationName
constexpr CallSite kRender2dHud = {0x4A64D0, 0x557320};           // -> CHud::Draw
constexpr CallSite kRender2dMessages = {0x4A64E4, 0x584550};      // -> CMessages::Display
constexpr CallSite kRender2dDarkel = {0x4A64E9, 0x429FE0};        // -> CDarkel::DrawMessages
constexpr CallSite kRender2dGarages = {0x4A64EE, 0x42F2B0};       // -> CGarages::PrintMessages
constexpr CallSite kIdleHudAfterFade = {0x4A6138, 0x5566E0};      // Idle -> CHud::DrawAfterFade
constexpr CallSite kIdleEndUpdate = {0x4A615C, 0x64A810};         // Idle -> RwCameraEndUpdate
constexpr CallSite kFrontendEndUpdate = {0x4A5D61, 0x64A810};     // FrontendIdle -> RwCameraEndUpdate
constexpr CallSite kBulletImpact1 = {0x5CC1F1, 0x5CEE60};         // CWeapon::FireInstantHit -> DoBulletImpact
constexpr CallSite kBulletImpact2 = {0x5D2CAB, 0x5CEE60};         // the shotgun's pellets
constexpr CallSite kUpdatePadsMouse = {0x4AB6CA, 0x4AD820};       // CPad::UpdatePads -> CPad::UpdateMouse

// CPlayerPed's vtable slot 8, ProcessControl.
constexpr uintptr_t kPlayerPedProcessControlSlot = 0x694D70 + 8 * 4;
constexpr uintptr_t kPlayerPedProcessControl = 0x537270;

// Functions with many callers, detoured: their first whole instructions.
struct Detour {
    uintptr_t fn;
    uint8_t bytes[8];
    unsigned len;
};
constexpr Detour kFindPlayerCoors = {0x4BC240, {0x0F, 0xB6, 0x05, 0xFB, 0x0A, 0xA1, 0x00}, 7};  // movzx eax, PlayerInFocus
constexpr Detour kCentreOfWorld = {0x4BC0A0, {0x80, 0x3D, 0x46, 0x0B, 0xA1, 0x00, 0x00}, 7};    // cmp byte [...], 0
constexpr Detour kCentreNoSniper = {0x4BC020, {0x80, 0x3D, 0x46, 0x0B, 0xA1, 0x00, 0x00}, 7};
constexpr Detour kLoadCollision = {0x62A380, {0x53, 0x56, 0x57, 0x55, 0x83, 0xEC, 0x10}, 7};    // push x4; sub esp, 10h
constexpr Detour kPedInflictDamage = {0x525B20, {0xD9, 0x05, 0x70, 0x41, 0x69, 0x00}, 6};       // fld [...]

// The game's window (RsGlobal.ps->window), null before it exists. Inline:
// the loader uses it too.
inline void *game_window() {
    void *ps = *reinterpret_cast<void **>(0x9B48D8 + 0x1C);  // RsGlobal.ps
    return ps ? *static_cast<void **>(ps) : nullptr;     // psGlobalType::window
}

// The Direct3D 9 device RenderWare draws with: SkyGFX's rwd3d9.dll
// (RwD3D9GetCurrentD3DDevice). Null without it (the game's own RenderWare
// is Direct3D 8, which the mod can't draw with).
IDirect3DDevice9 *d3d_device();

// The front-end menu is up (FrontEndMenuManager.m_bMenuActive).
bool menu_active();

// CPad's mouse state, as UpdateMouse leaves it: LMB, RMB, MMB, wheel up,
// wheel down, X1, X2, then the movement in mickeys.
struct MouseState {
    uint8_t lmb, rmb, mmb, wheel_up, wheel_down, x1, x2, pad;
    float x, y;
};
MouseState &new_mouse_state();
MouseState &old_mouse_state();
// UpdateMouse turns the movement round by the player's invert options
// (CMousePointerStateHelper) outside the menus: -1 where it did, else 1.
float mouse_sign_x();
float mouse_sign_y();

}  // namespace win
}  // namespace vc
