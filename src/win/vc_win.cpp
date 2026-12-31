// vc::init() on Windows: gta-vc.exe 1.0 exports nothing, so every function and
// global is a fixed address, found in the disassembly (and plugin-sdk's
// names for them). The loader checked the exe is 1.0 before anything runs.
#include "vc_win.h"

#include <windows.h>

#include <cstdio>
#include <cstring>

#include "log.h"
#include "vc.h"

namespace vc {

namespace {

// Instructions (and data) that encode the field offsets of vc_offsets.h, read
// with objdump from gta-vc.exe 1.0. The offsets come with the exe version, so
// a difference here most likely means another mod patched the instruction:
// it is logged, not fatal.
struct ByteCheck {
    uintptr_t addr;
    uint8_t bytes[12];
    unsigned len;
};
const ByteCheck kChecks[] = {
    {0x4AAFD0, {0x66, 0x83, 0xB9, 0xF0, 0x00, 0x00, 0x00, 0x00}, 8},  // CPad::GetSteeringLeftRight: cmp word [ecx+0F0h], 0: DisablePlayerControls
    {0x50A66B, {0xD9, 0x83, 0x54, 0x03, 0x00, 0x00}, 6},  // CPed::CalculateNewVelocity: fld [ebx+354h]: m_fHealth
    {0x50A6CC, {0xD9, 0x9B, 0x74, 0x03, 0x00, 0x00}, 6},  // CPed::CalculateNewVelocity: fstp [ebx+374h]: m_fRotationCur
    {0x50A69A, {0xD9, 0x83, 0x78, 0x03, 0x00, 0x00}, 6},  // CPed::CalculateNewVelocity: fld [ebx+378h]: m_fRotationDest
    {0x4BC26A, {0x83, 0xC1, 0x34}, 3},  // FindPlayerCoors: add ecx, 34h: an entity's matrix position
    {0x4BC0A9, {0xB8, 0xB8, 0x46, 0x7E, 0x00}, 5},  // FindPlayerCentreOfWorld: mov eax, offset TheCamera+30h: the camera's matrix position
    {0x593133, {0x8A, 0x45, 0x50, 0xC0, 0xE8, 0x03}, 6},  // CAutomobile::ProcessControl: mov al, [ebp+50h]; shr al, 3: m_type / m_status bits
    {0x4D7570, {0x8A, 0x47, 0x55, 0xC0, 0xE8, 0x02}, 6},  // mov al, [edi+55h]; shr al, 2: bOffscreen (bit 42 from m_type)
    {0x489333, {0x8B, 0x43, 0x4C}, 3},  // CEntity::UpdateRpHAnim: mov eax, [ebx+4Ch]: m_rwObject
    {0x4BADFD, {0xD9, 0x40, 0x70}, 3},  // CPhysical::ApplyMoveForce: fld [eax+70h]: m_vecMoveSpeed
    {0x402C94, {0xD9, 0x45, 0x1C}, 3},  // CAnimBlendAssociation::UpdateBlend: fld [ebp+1Ch]: blendDelta
    {0x402CED, {0x0F, 0xB7, 0x45, 0x2E, 0x83, 0xE0, 0x04}, 7},  // UpdateBlend: movzx eax, word [ebp+2Eh]; and eax, 4: flags, ASSOC_DELETEFADEDOUT
    {0x525A5C, {0x8D, 0x8D, 0x10, 0x02, 0x00, 0x00}, 6},  // lea ecx, [ebp+210h] for CPedIK::GetComponentPosition: m_pedIK
    {0x593120, {0x8B, 0xB5, 0x20, 0x01, 0x00, 0x00}, 6},  // CAutomobile::ProcessControl: mov esi, [ebp+120h]: pHandling
    {0x593126, {0x8B, 0x86, 0xCC, 0x00, 0x00, 0x00, 0x25, 0x00, 0x00, 0x02, 0x00}, 11},  // mov eax, [esi+0CCh]; and eax, 20000h: handling Flags, HANDLING_IS_HELI
    {0x593B94, {0xD8, 0x8D, 0xB8, 0x00, 0x00, 0x00}, 6},  // CAutomobile::ProcessControl: fmul [ebp+0B8h]: m_fMass
    {0x593145, {0xD9, 0x85, 0xF4, 0x04, 0x00, 0x00}, 6},  // CAutomobile::ProcessControl: fld [ebp+4F4h]: m_aWheelSpeed[1]
    {0x451C7D, {0x8B, 0x56, 0x04}, 3},  // CPool<CVehicle>::GetAt: mov edx, [esi+4]: the pool's flags
    {0x451C90, {0x69, 0xC0, 0xDC, 0x05, 0x00, 0x00}, 6},  // CPool<CVehicle>::GetAt: imul eax, eax, 5DCh: a vehicle pool entry
    {0x5DD510, {0x80, 0xBE, 0xA4, 0xF8, 0x97, 0x00, 0x00}, 7},  // cmp byte [esi+gFireManager+4], 0: m_aFires[].m_bIsOngoing
    {0x5DD52A, {0x8B, 0x86, 0xB4, 0xF8, 0x97, 0x00}, 6},  // mov eax, [esi+gFireManager+14h]: m_aFires[].m_pEntity
    {0x5DD859, {0x83, 0xC6, 0x30}, 3},  // add esi, 30h: sizeof(CFire)
    {0x5C4B48, {0x80, 0xBA, 0xAC, 0x0C, 0x78, 0x00, 0x00}, 7},  // cmp byte [edx+gaExplosion+24h], 0: m_nIteration
    {0x5C4B91, {0x83, 0xC2, 0x38, 0x83, 0xF9, 0x30}, 6},  // add edx, 38h; cmp ecx, 30h: sizeof(CExplosion), 48 of them
    {0x64A86A, {0xD9, 0x9E, 0x80, 0x00, 0x00, 0x00}, 6},  // RwCameraSetNearClipPlane: fstp [esi+80h]: nearPlane
    {0x64A93A, {0xD9, 0x9E, 0x84, 0x00, 0x00, 0x00}, 6},  // RwCameraSetFarClipPlane: fstp [esi+84h]: farPlane
    {0x4C8619, {0x8D, 0x42, 0x68}, 3},  // CRenderer::ScanWorld: lea eax, [edx+68h]: the RwCamera's viewWindow
    {0x42A016, {0xA1, 0xE4, 0x48, 0x9B, 0x00}, 5},  // mov eax, RsGlobal.maximumWidth (RsGlobal+0Ch)
    {0x4C8A6D, {0x68, 0x60, 0x75, 0x4C, 0x00}, 5},  // CRenderer::ScanWorld: push offset ScanSectorList_Priority
    {0x694D9C, {0x90, 0x56, 0x4F, 0x00}, 4},  // CPlayerPed vtable slot 11: CPed::Teleport (4F5690)
    {0x69ADBC, {0xD0, 0x2E, 0x59, 0x00}, 4},  // CAutomobile vtable slot 11: Teleport (592ED0)
    {0x6D7B60, {0xB0, 0xE2, 0x60, 0x00}, 4},  // CBike vtable slot 11: Teleport (60E2B0)
    {0x69B0E0, {0xD0, 0xFD, 0x59, 0x00}, 4},  // CBoat vtable slot 11: Teleport (59FDD0)
};

// RenderWare 3's getters are macros, so gta-vc.exe has no functions for them.
// RwCamera: RwObjectHasFrame (its frame at +4), ..., viewWindow at +0x68,
// farPlane at +0x84. RwFrame: its modelling matrix at +0x10. RwMatrix:
// right, flags, up, pad, at, pad, pos, pad.
void *camera_get_frame(void *camera) { return *reinterpret_cast<void **>(static_cast<uint8_t *>(camera) + 4); }
const float *camera_get_view_window(void *camera) {
    return reinterpret_cast<const float *>(static_cast<uint8_t *>(camera) + 0x68);
}
float camera_get_far_clip_plane(void *camera) {
    return *reinterpret_cast<const float *>(static_cast<uint8_t *>(camera) + 0x84);
}
void *frame_get_matrix(void *frame) { return static_cast<uint8_t *>(frame) + 0x10; }
float *matrix_get_right(void *m) { return static_cast<float *>(m); }
float *matrix_get_up(void *m) { return static_cast<float *>(m) + 4; }
float *matrix_get_at(void *m) { return static_cast<float *>(m) + 8; }
float *matrix_get_pos(void *m) { return static_cast<float *>(m) + 12; }
// RwMatrixUpdate: the matrix is no longer known to be orthonormal or the identity.
void matrix_update(void *m) {
    constexpr uint32_t kTypeMask = 0x3, kInternalIdentity = 0x20000;
    static_cast<uint32_t *>(m)[3] &= ~(kTypeMask | kInternalIdentity);
}

template <typename T>
void at(T &out, uintptr_t address) {
    out = reinterpret_cast<T>(address);
}

}  // namespace

bool init(std::string &error) {
    at(api.CGame_Process, 0x4A4410);
    at(api.CCamera_Process, 0x46C58C);
    at(api.RenderScene, 0x4A6570);
    at(api.CHud_Draw, 0x557320);
    at(api.CHud_DrawAfterFade, 0x5566E0);
    at(api.CMessages_Display, 0x584550);
    at(api.CDarkel_DrawMessages, 0x429FE0);
    at(api.CGarages_PrintMessages, 0x42F2B0);
    at(api.CPickups_RenderPickUpText, 0x43E5E0);
    at(api.DisplayRadioStationName, 0x5F9EE0);
    at(api.CColStore_LoadCollision, 0x62A380);
    at(api.FindPlayerCentreOfWorld, 0x4BC0A0);
    at(api.FindPlayerCentreOfWorld_NoSniperShift, 0x4BC020);
    at(api.FindPlayerCoors, 0x4BC240);
    at(api.CClouds_RenderBackground, 0x53F650);
    at(api.CClouds_RenderHorizon, 0x53F380);
    at(api.CRenderer_ScanWorld, 0x4C85E0);
    at(api.CRenderer_ScanSectorPoly, 0x4C8FE0);
    at(api.RenderEffects, 0x4A6510);
    at(api.CPlayerPed_ProcessControl, 0x537270);
    at(api.cAudioManager_Service, 0x5F9E50);  // cDMAudio::Service
    at(api.CWeapon_DoBulletImpact, 0x5CEE60);

    at(api.FindPlayerPed, 0x4BC120);
    at(api.FindPlayerVehicle, 0x4BC1E0);
    at(api.FindPlayerEntity, 0x4BC1B0);
    at(api.ProcessLineOfSight, 0x4D92D0);
    at(api.CalculateDerivedValues, 0x46C3B6);
    at(api.SetFOV, 0x54A2E0);
    at(api.LoadScene, 0x40AF60);
    at(api.LoadSceneCollision, 0x40AF30);
    at(api.CCamera_DrawBordersForWideScreen, 0x46FC1C);
    at(api.AddCollisionNeededAtPosn, 0x62A6B0);
    at(api.GetPedRef, 0x4C0020);
    at(api.GetVehicleRef, 0x4BFFE0);
    at(api.GetObjectRef, 0x4BFFA0);
    at(api.GetPed, 0x4C0000);
    at(api.GetVehicle, 0x4BFFC0);
    at(api.GetObject, 0x4BFF80);
    at(api.PedInflictDamage, 0x525B20);
    at(api.VehicleInflictDamage, 0x5B9020);
    at(api.ApplyMoveForce, 0x4BADC0);
    at(api.AddExplosion, 0x5C5720);
    at(api.PlayFrontEndSound, 0x5F9960);
    at(api.ReportCollision, 0x5F99A0);
    at(api.TeleportFns[0], 0x4F5690);  // CPed
    at(api.TeleportFns[1], 0x592ED0);  // CAutomobile
    at(api.TeleportFns[2], 0x60E2B0);  // CBike
    at(api.TeleportFns[3], 0x59FDD0);  // CBoat
    at(api.ScanSectorList_Priority, 0x4C7560);
    at(api.DrawAnyRect, 0x5779B0);
    at(api.WorldAdd, 0x4DB3F0);
    at(api.WorldRemove, 0x4DB310);
    at(api.MatrixUpdateRW, 0x4DF8F0);
    at(api.UpdateRwFrame, 0x489360);
    at(api.UpdateRpHAnim, 0x489330);
    at(api.BlendAnimation, 0x405640);
    at(api.GetAssociation, 0x407780);
    at(api.GetAnimHierarchyFromSkinClump, 0x57F250);
    at(api.RpHAnimIDGetIndex, 0x646390);
    at(api.RpHAnimHierarchyGetMatrixArray, 0x646370);
    at(api.RemoveBuildingsNotInArea, 0x40DAA0);
    at(api.GetWaterLevel, 0x5C2C80);
    at(api.GetComponentPosition, 0x52F9B0);

    at(api.RwCameraSetNearClipPlane, 0x64A860);
    api.RwCameraGetFarClipPlane = &camera_get_far_clip_plane;
    api.RwCameraGetFrame = &camera_get_frame;
    api.RwCameraGetViewWindow = &camera_get_view_window;
    api.RwFrameGetMatrix = &frame_get_matrix;
    api.RwMatrixGetRight = &matrix_get_right;
    api.RwMatrixGetUp = &matrix_get_up;
    api.RwMatrixGetAt = &matrix_get_at;
    api.RwMatrixGetPos = &matrix_get_pos;
    api.RwMatrixUpdate = &matrix_update;
    at(api.RwFrameUpdateObjects, 0x644D00);
    at(api.RwFrameOrthoNormalize, 0x645320);
    at(api.RwIm3DTransform, 0x65AE90);
    at(api.RwIm3DRenderIndexedPrimitive, 0x65AF90);
    at(api.RwIm3DEnd, 0x65AF60);
    at(api.RwRenderStateSet, 0x649BA0);
    at(api.RwRenderStateGet, 0x649BF0);

    at(api.TheCamera, 0x7E4688);
    at(api.Scene, 0x8100B8);
    at(api.Pads, 0x7DBCB0);
    at(api.DMAudio, 0xA10B8A);
    at(api.MusicManager, 0x980038);
    at(api.pIgnoreEntity, 0x9B6E58);
    at(api.ms_fFOV, 0x696658);
    at(api.ms_fNearClipZ, 0x978534);
    at(api.CloudsCameraRoll, 0x978D30);
    at(api.CloudsHorizonTilt, 0x97874C);
    at(api.CloudsColourTop, 0xA0D8AC);
    at(api.CloudsColourBottom, 0x97F280);
    at(api.currArea, 0x978810);
    at(api.IsPlayerOnAMission, 0x44FE30);
    at(api.RsGlobal, 0x9B48D8);
    at(api.UserPause, 0xA10B36);
    at(api.CodePause, 0xA10B76);
    at(api.TimeInMilliseconds, 0x974B2C);
    at(api.TimeScale, 0x97F264);
    at(api.ReplayMode, 0xA10AF6);
    at(api.CutsceneRunning, 0xA10AB2);
    at(api.AmbientRed, 0x978D18);
    at(api.AmbientGreen, 0xA0D8CC);
    at(api.AmbientBlue, 0xA0FCA8);
    at(api.DirectionalRed, 0x978D3C);
    at(api.DirectionalGreen, 0xA0D058);
    at(api.DirectionalBlue, 0xA0FC7C);
    at(api.Wind, 0x97533C);
    at(api.FireManager, 0x97F8A0);
    at(api.VehiclePool, 0xA0FDE4);
    at(api.AutomobileVtable, 0x69AD90);
    at(api.HeliVtable, 0x69C21C);
    at(api.Explosions, 0x780C88);

    int changed = 0;
    for (const ByteCheck &check : kChecks) {
        if (std::memcmp(reinterpret_cast<const void *>(check.addr), check.bytes, check.len) == 0) continue;
        char found[3 * sizeof check.bytes + 1] = {};
        for (unsigned i = 0; i < check.len; ++i)
            std::snprintf(found + 3 * i, 4, "%02X ", reinterpret_cast<const uint8_t *>(check.addr)[i]);
        Log("vc: unexpected bytes at %08X: %s(patched by another mod?)", unsigned(check.addr), found);
        ++changed;
    }
    if (changed) Log("vc: %d of %u offset checks differ; going on, the exe is 1.0", changed, unsigned(sizeof kChecks / sizeof kChecks[0]));
    error.clear();
    return true;
}

namespace win {

IDirect3DDevice9 *d3d_device() {
    using GetDevice = void *(*)();
    static GetDevice get = [] {
        HMODULE rwd3d9 = GetModuleHandleA("rwd3d9.dll");
        auto fn = rwd3d9 ? reinterpret_cast<GetDevice>(reinterpret_cast<void *>(
                               GetProcAddress(rwd3d9, "RwD3D9GetCurrentD3DDevice")))
                         : nullptr;
        if (!fn)
            Log("render: no rwd3d9.dll (SkyGFX's Direct3D 9 RenderWare driver): the game draws with Direct3D 8, "
                "which the mod can't draw over; no lens, OSD or overlay");
        return fn;
    }();
    return get ? static_cast<IDirect3DDevice9 *>(get()) : nullptr;
}

bool menu_active() { return *reinterpret_cast<const bool *>(0x869668); }

MouseState &new_mouse_state() { return *reinterpret_cast<MouseState *>(0x94D788); }
MouseState &old_mouse_state() { return *reinterpret_cast<MouseState *>(0x936908); }

// MousePointerStateHelper.bInvertHorizontally and bInvertVertically.
float mouse_sign_x() { return !menu_active() && *reinterpret_cast<const bool *>(0xA10A4C) ? -1.0f : 1.0f; }
float mouse_sign_y() { return !menu_active() && *reinterpret_cast<const bool *>(0xA10A4D) ? -1.0f : 1.0f; }

}  // namespace win
}  // namespace vc
