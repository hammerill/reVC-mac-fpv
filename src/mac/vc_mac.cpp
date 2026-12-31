// vc::init() on macOS: the reVC executable exports its symbols, so dlsym()
// finds every function and global; kChecks re-checks the field offsets.
#include "vc.h"

#include <dlfcn.h>

#include <cstdio>
#include <cstring>

namespace vc {

namespace {

struct OffsetCheck {
    const char *symbol;
    uint32_t offset;
    uint32_t instruction;
};

// Read with objdump from the macOS reVC build. Comments name the field whose
// offset the instruction encodes.
constexpr OffsetCheck kChecks[] = {
    {"_ZN4CPad20GetSteeringLeftRightEv", 0x0, 0x7941e008},     // ldrh w8, [x0, #0xf0]: DisablePlayerControls
    {"_ZN4CPed20CalculateNewVelocityEv", 0x38, 0xbd444e60},   // ldr s0, [x19, #0x44c]: m_fHealth
    {"_ZN4CPed20CalculateNewVelocityEv", 0x50, 0xbd446e60},   // ldr s0, [x19, #0x46c]: m_fRotationCur
    {"_ZN4CPed20CalculateNewVelocityEv", 0xdc, 0xbd447261},   // ldr s1, [x19, #0x470]: m_fRotationDest
    {"_ZN4CPed14IsPedInControlEv", 0xc, 0xf940c408},          // ldr x8, [x0, #0x188]: the ped flags
    {"_ZN4CPed14IsPedInControlEv", 0x10, 0xf275051f},         // tst x8, #0x1800: bIsInTheAir, bIsLanding
    {"_Z15FindPlayerCoorsv", 0x5c, 0x9100e128},               // add x8, x9, #0x38: entity matrix position
    {"_Z8SpawnCari", 0x244, 0x9278e929},                      // CEntity::m_type / m_status bits
    {"_Z16RwCameraGetFramePKN2rw6CameraE", 0x0, 0xf9400400},  // ldr x0, [x0, #0x8]
    {"_ZN10CPlaceable10SetHeadingEf", 0x14, 0xbd403808},      // ldr s8, [x0, #0x38]: takes the CMatrix
    {"_ZN7CClouds16RenderBackgroundEsssssss", 0x58, 0x91008280},  // add x0, x20, #0x20: TheCamera.GetUp()
    {"_ZN7CClouds16RenderBackgroundEsssssss", 0xb4, 0xbd400b41},  // ldr s1, [x26, #0x8]: SCREEN_WIDTH
    {"_ZN9CRenderer9ScanWorldEv", 0x108, 0xbd40faa0},             // ldr s0, [x21, #0xf8]: LODDistMultiplier
    {"_ZN9CRenderer21SetupEntityVisibilityEP7CEntity", 0x9c, 0xf9402e69},  // ldr x9, [x19, #0x58]: m_rwObject
    {"_ZN9CRenderer21SetupEntityVisibilityEP7CEntity", 0xa0, 0x926e0108},  // and x8, x8, #0x40000: bIsVisible
    {"_ZN6CWorld28ProcessLineOfSightSectorListER8CPtrListRK8CColLineR9CColPointRfRP7CEntitybbb", 0x1b8,
     0x374001c8},                                                   // tbnz w8, #0x8: bUsesCollision
    {"_ZN6CWorld7ProcessEv", 0x18c, 0xb75001e8},                    // tbnz x8, #0x2a: bOffscreen
    {"_ZN9CPhysical14ApplyMoveForceEfff", 0x18, 0xfc484001},        // ldur d1, [x0, #0x84]: m_vecMoveSpeed
    {"_ZN9CPhysical14ApplyTurnForceEffffff", 0x84, 0xfd404a61},     // ldr d1, [x19, #0x90]: m_vecTurnSpeed
    {"_ZN21CAnimBlendAssociation11UpdateBlendEf", 0x10, 0x2d450402},  // ldp s2, s1, [x0, #0x28]: blendDelta
    {"_ZN21CAnimBlendAssociation11UpdateBlendEf", 0x30, 0x3940fa68},  // ldrb w8, [x19, #0x3e]: flags
    {"_ZN4CPed16InvestigateEventEv", 0x4c0, 0x528000e2},            // mov w2, #0x7: ANIM_STD_IDLE_CAM
    {"_ZN7CWeapon14FireInstantHitEP7CEntityP7CVector", 0x540, 0x910b02e0},  // add x0, x23, #0x2c0: m_pedIK
    {"_ZN11CAutomobile14ProcessControlEv", 0x22b8, 0xf940b268},     // ldr x8, [x19, #0x160]: pHandling
    {"_ZN11CAutomobile14ProcessControlEv", 0x22bc, 0xb940cd08},     // ldr w8, [x8, #0xcc]: handling Flags
    {"_ZN11CAutomobile14ProcessControlEv", 0x2eb8, 0xbd40d260},     // ldr s0, [x19, #0xd0]: m_fMass
    {"_ZN11CAutomobile14ProcessControlEv", 0x3df4, 0xbd45f260},     // ldr s0, [x19, #0x5f0]: m_aWheelSpeed[1]
    {"_ZN6CPools10GetVehicleEi", 0x28, 0x5280de0a},          // mov w10, #0x6f0: vehicle pool entry size
    {"_ZN12CFireManager15FindNearestFireE7CVectorPf", 0x4, 0x9100400a},   // add x10, x0, #0x10: m_aFires
    {"_ZN12CFireManager15FindNearestFireE7CVectorPf", 0x20, 0x9100e14a},  // add x10, x10, #0x38: sizeof(CFire)
    {"_ZN10CExplosion25GetExplosionActiveCounterEh", 0x10, 0x39c0b500},   // ldrsb w0, [x8, #0x2d]
    {"_ZN10CExplosion20GetExplosionPositionEh", 0xc, 0x8b081928},         // add x8, x9, x8, lsl #6: 0x40 each
};

template <typename T>
void resolve(T &out, const char *symbol, std::string &missing) {
    void *p = dlsym(RTLD_MAIN_ONLY, symbol);
    if (!p) missing += std::string("  missing symbol ") + symbol + "\n";
    out = reinterpret_cast<T>(p);
}

}  // namespace

bool init(std::string &error) {
    std::string missing;
#define R(member, symbol) resolve(api.member, symbol, missing)
    R(CGame_Process, "_ZN5CGame7ProcessEv");
    R(CCamera_Process, "_ZN7CCamera7ProcessEv");
    R(RenderScene, "_Z11RenderScenev");
    R(CHud_Draw, "_ZN4CHud4DrawEv");
    R(CHud_DrawAfterFade, "_ZN4CHud13DrawAfterFadeEv");
    R(CMessages_Display, "_ZN9CMessages7DisplayEv");
    R(CDarkel_DrawMessages, "_ZN7CDarkel12DrawMessagesEv");
    R(CGarages_PrintMessages, "_ZN8CGarages13PrintMessagesEv");
    R(CPickups_RenderPickUpText, "_ZN8CPickups16RenderPickUpTextEv");
    R(DisplayRadioStationName, "_ZN13cMusicManager23DisplayRadioStationNameEv");
    R(CColStore_LoadCollision, "_ZN9CColStore13LoadCollisionERK9CVector2D");
    R(FindPlayerCentreOfWorld, "_Z23FindPlayerCentreOfWorldi");
    R(FindPlayerCentreOfWorld_NoSniperShift, "_Z37FindPlayerCentreOfWorld_NoSniperShiftv");
    R(FindPlayerCoors, "_Z15FindPlayerCoorsv");
    R(CClouds_RenderBackground, "_ZN7CClouds16RenderBackgroundEsssssss");
    R(CClouds_RenderHorizon, "_ZN7CClouds13RenderHorizonEv");
    R(CRenderer_ScanWorld, "_ZN9CRenderer9ScanWorldEv");
    R(CRenderer_ScanSectorPoly, "_ZN9CRenderer14ScanSectorPolyEPN2rw3V2dEiPFvP8CPtrListE");
    R(RenderEffects, "_Z13RenderEffectsv");
    R(CPlayerPed_ProcessControl, "_ZN10CPlayerPed14ProcessControlEv");
    R(cAudioManager_Service, "_ZN13cAudioManager7ServiceEv");
    R(CWeapon_DoBulletImpact, "_ZN7CWeapon14DoBulletImpactEP7CEntityS1_P7CVectorS3_P9CColPoint9CVector2D");

    R(FindPlayerPed, "_Z13FindPlayerPedv");
    R(FindPlayerVehicle, "_Z17FindPlayerVehiclev");
    R(FindPlayerEntity, "_Z16FindPlayerEntityv");
    R(ProcessLineOfSight, "_ZN6CWorld18ProcessLineOfSightERK7CVectorS2_R9CColPointRP7CEntitybbbbbbbb");
    R(CalculateDerivedValues, "_ZN7CCamera22CalculateDerivedValuesEv");
    R(SetFOV, "_ZN5CDraw6SetFOVEf");
    R(LoadScene, "_ZN10CStreaming9LoadSceneERK7CVector");
    R(AddCollisionNeededAtPosn, "_ZN9CColStore24AddCollisionNeededAtPosnERK9CVector2D");
    R(GetPedRef, "_ZN6CPools9GetPedRefEP4CPed");
    R(GetVehicleRef, "_ZN6CPools13GetVehicleRefEP8CVehicle");
    R(GetObjectRef, "_ZN6CPools12GetObjectRefEP7CObject");
    R(GetPed, "_ZN6CPools6GetPedEi");
    R(GetVehicle, "_ZN6CPools10GetVehicleEi");
    R(GetObject, "_ZN6CPools9GetObjectEi");
    R(PedInflictDamage, "_ZN4CPed13InflictDamageEP7CEntity11eWeaponTypef14ePedPieceTypesh");
    R(VehicleInflictDamage, "_ZN8CVehicle13InflictDamageEP7CEntity11eWeaponTypef7CVector");
    R(ApplyMoveForce, "_ZN9CPhysical14ApplyMoveForceEfff");
    R(AddExplosion, "_ZN10CExplosion12AddExplosionEP7CEntityS1_14eExplosionTypeRK7CVectorjb");
    R(PlayFrontEndSound, "_ZN8cDMAudio17PlayFrontEndSoundEtj");
    R(ReportCollision, "_ZN8cDMAudio15ReportCollisionEP7CEntityS1_hhff");
    R(TeleportFns[0], "_ZN4CPed8TeleportE7CVector");
    R(TeleportFns[1], "_ZN11CAutomobile8TeleportE7CVector");
    R(TeleportFns[2], "_ZN5CBike8TeleportE7CVector");
    R(TeleportFns[3], "_ZN5CBoat8TeleportE7CVector");
    R(ScanSectorList_Priority, "_ZN9CRenderer23ScanSectorList_PriorityEP8CPtrList");
    R(DrawAnyRect, "_ZN9CSprite2d11DrawAnyRectEffffffffRK5CRGBAS2_S2_S2_");
    R(WorldAdd, "_ZN6CWorld3AddEP7CEntity");
    R(WorldRemove, "_ZN6CWorld6RemoveEP7CEntity");
    R(MatrixUpdateRW, "_ZN7CMatrix8UpdateRWEv");
    R(UpdateRwFrame, "_ZN7CEntity13UpdateRwFrameEv");
    R(UpdateRpHAnim, "_ZN7CEntity13UpdateRpHAnimEv");
    R(BlendAnimation, "_ZN12CAnimManager14BlendAnimationEPN2rw5ClumpE12AssocGroupId11AnimationIdf");
    R(GetAssociation, "_Z30RpAnimBlendClumpGetAssociationPN2rw5ClumpEj");
    R(GetAnimHierarchyFromSkinClump, "_Z29GetAnimHierarchyFromSkinClumpPN2rw5ClumpE");
    R(RpHAnimIDGetIndex, "_Z17RpHAnimIDGetIndexPN2rw14HAnimHierarchyEi");
    R(RpHAnimHierarchyGetMatrixArray, "_Z30RpHAnimHierarchyGetMatrixArrayPN2rw14HAnimHierarchyE");
    R(RemoveBuildingsNotInArea, "_ZN10CStreaming24RemoveBuildingsNotInAreaEi");
    R(GetWaterLevel, "_ZN11CWaterLevel13GetWaterLevelEfffPfb");
    R(GetComponentPosition, "_ZN6CPedIK20GetComponentPositionERN2rw3V3dEj");

    R(RwCameraSetNearClipPlane, "_Z24RwCameraSetNearClipPlanePN2rw6CameraEf");
    R(RwCameraGetFarClipPlane, "_Z23RwCameraGetFarClipPlanePKN2rw6CameraE");
    R(RwCameraGetFrame, "_Z16RwCameraGetFramePKN2rw6CameraE");
    R(RwCameraGetViewWindow, "_Z21RwCameraGetViewWindowPKN2rw6CameraE");
    R(RwFrameGetMatrix, "_Z16RwFrameGetMatrixPN2rw5FrameE");
    R(RwMatrixGetRight, "_Z16RwMatrixGetRightPN2rw6MatrixE");
    R(RwMatrixGetUp, "_Z13RwMatrixGetUpPN2rw6MatrixE");
    R(RwMatrixGetAt, "_Z13RwMatrixGetAtPN2rw6MatrixE");
    R(RwMatrixGetPos, "_Z14RwMatrixGetPosPN2rw6MatrixE");
    R(RwMatrixUpdate, "_Z14RwMatrixUpdatePN2rw6MatrixE");
    R(RwFrameUpdateObjects, "_Z20RwFrameUpdateObjectsPN2rw5FrameE");
    R(RwFrameOrthoNormalize, "_Z21RwFrameOrthoNormalizePN2rw5FrameE");
    R(RwIm3DTransform, "_Z15RwIm3DTransformPN2rw3gl310Im3DVertexEjPNS_6MatrixEj");
    R(RwIm3DRenderIndexedPrimitive, "_Z28RwIm3DRenderIndexedPrimitive15RwPrimitiveTypePti");
    R(RwIm3DEnd, "_Z9RwIm3DEndv");
    R(RwRenderStateSet, "_Z16RwRenderStateSet13RwRenderStatePv");
    R(RwRenderStateGet, "_Z16RwRenderStateGet13RwRenderStatePv");

    R(TheCamera, "TheCamera");
    R(Scene, "Scene");
    R(Pads, "Pads");
    R(DMAudio, "DMAudio");
    R(MusicManager, "MusicManager");
    R(pIgnoreEntity, "_ZN6CWorld13pIgnoreEntityE");
    R(ms_fFOV, "_ZN5CDraw7ms_fFOVE");
    R(ms_fNearClipZ, "_ZN5CDraw13ms_fNearClipZE");
    R(CloudsCameraRoll, "_ZN7CClouds13ms_cameraRollE");
    R(CloudsHorizonTilt, "_ZN7CClouds14ms_HorizonTiltE");
    R(CloudsColourTop, "_ZN7CClouds12ms_colourTopE");
    R(CloudsColourBottom, "_ZN7CClouds15ms_colourBottomE");
    R(currArea, "_ZN5CGame8currAreaE");
    R(IsPlayerOnAMission, "_ZN11CTheScripts18IsPlayerOnAMissionEv");
    R(RsGlobal, "RsGlobal");
    R(UserPause, "_ZN6CTimer11m_UserPauseE");
    R(CodePause, "_ZN6CTimer11m_CodePauseE");
    R(TimeInMilliseconds, "_ZN6CTimer22m_snTimeInMillisecondsE");
    api.TimeScale = static_cast<float *>(dlsym(RTLD_MAIN_ONLY, "_ZN6CTimer13ms_fTimeScaleE"));
    R(ReplayMode, "_ZN7CReplay4ModeE");
    // Only for flights in cutscenes (the bars, the launch point, the recall
    // at their end): not required, so a build without them still flies.
    api.CutsceneRunning = static_cast<bool *>(dlsym(RTLD_MAIN_ONLY, "_ZN12CCutsceneMgr10ms_runningE"));
    api.CCamera_DrawBordersForWideScreen = reinterpret_cast<decltype(api.CCamera_DrawBordersForWideScreen)>(
        dlsym(RTLD_MAIN_ONLY, "_ZN7CCamera24DrawBordersForWideScreenEv"));
    api.LoadSceneCollision = reinterpret_cast<decltype(api.LoadSceneCollision)>(
        dlsym(RTLD_MAIN_ONLY, "_ZN10CStreaming18LoadSceneCollisionERK7CVector"));
    R(AmbientRed, "_ZN10CTimeCycle20m_fCurrentAmbientRedE");
    R(AmbientGreen, "_ZN10CTimeCycle22m_fCurrentAmbientGreenE");
    R(AmbientBlue, "_ZN10CTimeCycle21m_fCurrentAmbientBlueE");
    R(DirectionalRed, "_ZN10CTimeCycle24m_fCurrentDirectionalRedE");
    R(DirectionalGreen, "_ZN10CTimeCycle26m_fCurrentDirectionalGreenE");
    R(DirectionalBlue, "_ZN10CTimeCycle25m_fCurrentDirectionalBlueE");
    R(Wind, "_ZN8CWeather4WindE");
    R(FireManager, "gFireManager");
    R(VehiclePool, "_ZN6CPools15ms_pVehiclePoolE");
    R(AutomobileVtable, "_ZTV11CAutomobile");
    R(HeliVtable, "_ZTV5CHeli");
#undef R
    // A vptr points two slots into the vtable (offset to top, typeinfo).
    if (api.AutomobileVtable) api.AutomobileVtable = static_cast<uint8_t *>(api.AutomobileVtable) + 16;
    if (api.HeliVtable) api.HeliVtable = static_cast<uint8_t *>(api.HeliVtable) + 16;
    // gaExplosion is static: reach it through the position of the first one.
    CVector *(*explosion_position)(uint8_t) = nullptr;
    resolve(explosion_position, "_ZN10CExplosion20GetExplosionPositionEh", missing);
    if (explosion_position) api.Explosions = reinterpret_cast<uint8_t *>(explosion_position(0)) - 4;

    for (const OffsetCheck &check : kChecks) {
        auto *code = static_cast<const uint8_t *>(dlsym(RTLD_MAIN_ONLY, check.symbol));
        if (!code) {
            missing += std::string("  missing symbol ") + check.symbol + "\n";
            continue;
        }
        uint32_t instruction;
        std::memcpy(&instruction, code + check.offset, sizeof instruction);
        if (instruction != check.instruction) {
            char line[256];
            std::snprintf(line, sizeof line, "  %s+0x%x: expected %08x, found %08x\n", check.symbol, check.offset,
                          check.instruction, instruction);
            missing += line;
        }
    }
    if (!missing.empty()) {
        error = "this reVC build doesn't match the one the mod was made for:\n" + missing;
        api = Api{};
        return false;
    }
    return true;
}

}  // namespace vc
