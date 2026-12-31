// The game: GTA Vice City on macOS (reVC, arm64) or on Windows (gta-vc.exe
// 1.0, x86).
//
// macOS (mac/vc_mac.cpp): functions and globals are found by their exported
// symbol names with dlsym(). Windows (win/vc_win.cpp): they are fixed
// addresses in the 1.0 executable. Struct field offsets were read from the
// game's own code, and init() re-checks each one against the instruction
// that uses it (on Windows also the bytes at every address the mod hooks), so
// a different build turns the mod off instead of corrupting the game.
#pragma once

#include <cstdint>
#include <string>

// Member functions of the game are __thiscall on 32-bit Windows (the object
// in ECX); macOS has one calling convention.
#if defined(_WIN32)
#define VC_THISCALL __thiscall
// A CVector returned by value comes back through a hidden pointer, which the
// caller pops (MSVC's convention, which the game was built with).
#define VC_AGGREGATE_RETURN __attribute__((callee_pop_aggregate_return(0)))
#else
#define VC_THISCALL
#define VC_AGGREGATE_RETURN
#endif

namespace vc {

struct CVector {
    float x, y, z;
};

// CMatrix: right (actually left for the camera), forward, up, position.
struct CMatrix {
    CVector right;
    float pad0;
    CVector forward;
    float pad1;
    CVector up;
    float pad2;
    CVector pos;
    float pad3;
};

struct CColPoint {
    CVector point;
    int pad1;
    CVector normal;
    int pad2;
    uint8_t surfaceA, pieceA, surfaceB, pieceB;
    float depth;
};

struct CRGBA {
    uint8_t r, g, b, a;
};

struct RwV2d {
    float x, y;
};

struct CEntity;  // opaque; fields through the accessors below

enum class EntityType : uint8_t { Nothing = 0, Building = 1, Vehicle = 2, Ped = 3, Object = 4, Dummy = 5 };

// eSound: the frontend menu's sounds.
enum FrontendSound : uint16_t { kSoundHighlight = 195, kSoundSelect = 196, kSoundBack = 197, kSoundError = 198 };
constexpr int kWeaponRammedByCar = 39;
constexpr int kPedPieceTorso = 0;
constexpr int kExplosionGrenade = 0;
constexpr uint8_t kSurfacePlastic = 24;
constexpr int kAssocGroupStd = 0;
constexpr int kAnimIdleCam = 7;   // ANIM_STD_IDLE_CAM: a tourist holding a camera in both hands (partial, looped)
constexpr int kAnimIdle = 3;      // ANIM_STD_IDLE
constexpr int kBoneHead = 5, kBoneNeck = 4, kBoneRightHand = 24, kBoneRightFinger = 25, kBoneLeftHand = 34,
              kBoneLeftFinger = 35;

// Resolves everything and checks the offsets. False (and the reasons) when
// the running executable isn't the build the mod was made for.
bool init(std::string &error);

// Function types the hooks share with Api: the game's own calling conventions.
using VoidFn = void (*)();
using ThisFn = void(VC_THISCALL *)(void *self);
using CoorsFn = CVector(VC_AGGREGATE_RETURN *)();

// --- function pointers (null until init() succeeded) ---------------------------
struct Api {
    // game functions the mod detours
    void (*CGame_Process)();
    void(VC_THISCALL *CCamera_Process)(void *camera);
    void (*RenderScene)();
    void (*CHud_Draw)();
    void (*CHud_DrawAfterFade)();
    void (*CMessages_Display)();
    void (*CDarkel_DrawMessages)();
    void (*CGarages_PrintMessages)();
    void (*CPickups_RenderPickUpText)();
    void(VC_THISCALL *DisplayRadioStationName)(void *music_manager);
    void (*CColStore_LoadCollision)(const float pos2d[2]);
    const CVector *(*FindPlayerCentreOfWorld)(int player);
    const CVector *(*FindPlayerCentreOfWorld_NoSniperShift)();
    CoorsFn FindPlayerCoors;
    void (*CClouds_RenderBackground)(int16_t top_r, int16_t top_g, int16_t top_b, int16_t bottom_r,
                                     int16_t bottom_g, int16_t bottom_b, int16_t alpha);
    void (*CClouds_RenderHorizon)();
    void (*CRenderer_ScanWorld)();
    void (*CRenderer_ScanSectorPoly)(RwV2d *poly, int count, void (*scan)(void *list));
    void (*RenderEffects)();
    void(VC_THISCALL *CPlayerPed_ProcessControl)(CEntity *ped);
    // macOS: cAudioManager::Service(AudioManager); Windows: cDMAudio::Service(DMAudio), which calls it
    void(VC_THISCALL *cAudioManager_Service)(void *audio_manager);
    // CWeapon::DoBulletImpact(shooter, victim, source, target, colpoint, ahead): every instant-hit bullet
    void(VC_THISCALL *CWeapon_DoBulletImpact)(void *weapon, CEntity *shooter, CEntity *victim, CVector *source, CVector *target,
                                   CColPoint *point, float ahead_x, float ahead_y);
    // PedInflictDamage (below) is detoured too
    // CCamera::DrawBordersForWideScreen: the cutscenes' black bars (Windows: its call in Render2dStuff)
    void(VC_THISCALL *CCamera_DrawBordersForWideScreen)(void *camera);

    // game functions the mod calls
    CEntity *(*FindPlayerPed)();
    CEntity *(*FindPlayerVehicle)();
    CEntity *(*FindPlayerEntity)();
    bool (*ProcessLineOfSight)(const CVector &from, const CVector &to, CColPoint &point, CEntity *&entity,
                               bool buildings, bool vehicles, bool peds, bool objects, bool dummies,
                               bool ignoreSeeThrough, bool ignoreSomeObjects, bool ignoreShootThrough);
    void(VC_THISCALL *CalculateDerivedValues)(void *camera);
    void (*SetFOV)(float fov);
    void (*LoadScene)(const CVector &pos);
    void (*LoadSceneCollision)(const CVector &pos);  // CColStore::LoadCollision there, loaded at once
    void (*AddCollisionNeededAtPosn)(const float pos2d[2]);
    int (*GetPedRef)(CEntity *);
    int (*GetVehicleRef)(CEntity *);
    int (*GetObjectRef)(CEntity *);
    CEntity *(*GetPed)(int);
    CEntity *(*GetVehicle)(int);
    CEntity *(*GetObject)(int);
    bool(VC_THISCALL *PedInflictDamage)(CEntity *ped, CEntity *by, int weapon, float damage, int piece, uint8_t direction);
    void(VC_THISCALL *VehicleInflictDamage)(CEntity *vehicle, CEntity *by, int weapon, float damage, CVector at);
    void(VC_THISCALL *ApplyMoveForce)(CEntity *physical, float x, float y, float z);
    bool (*AddExplosion)(CEntity *victim, CEntity *creator, int type, const CVector &pos, uint32_t lifetime,
                         bool sound);
    void(VC_THISCALL *PlayFrontEndSound)(void *dmaudio, uint16_t sound, uint32_t volume);
    void(VC_THISCALL *ReportCollision)(void *dmaudio, CEntity *a, CEntity *b, uint8_t surfaceA, uint8_t surfaceB, float power,
                            float velocity);
    using TeleportFn = void(VC_THISCALL *)(CEntity *entity, CVector pos);
    TeleportFn TeleportFns[4];  // CPed, CAutomobile, CBike, CBoat
    void (*ScanSectorList_Priority)(void *list);  // only compared with
    void (*DrawAnyRect)(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4,
                        const CRGBA &c1, const CRGBA &c2, const CRGBA &c3, const CRGBA &c4);
    bool (*IsPlayerOnAMission)();
    void (*WorldAdd)(CEntity *);
    void (*WorldRemove)(CEntity *);
    void(VC_THISCALL *MatrixUpdateRW)(CMatrix *matrix);  // an entity's matrix to its RwFrame
    void(VC_THISCALL *UpdateRwFrame)(CEntity *);
    void(VC_THISCALL *UpdateRpHAnim)(CEntity *);
    void *(*BlendAnimation)(void *clump, int group, int anim, float delta);
    void *(*GetAssociation)(void *clump, uint32_t anim);
    void *(*GetAnimHierarchyFromSkinClump)(void *clump);
    int (*RpHAnimIDGetIndex)(void *hierarchy, int bone);
    float *(*RpHAnimHierarchyGetMatrixArray)(void *hierarchy);  // RwMatrix[], 16 floats each
    void (*RemoveBuildingsNotInArea)(int area);
    bool (*GetWaterLevel)(float x, float y, float z, float *level, bool dont_check_z);
    void(VC_THISCALL *GetComponentPosition)(void *ped_ik, CVector &out, uint32_t node);  // CPedIK

    // RenderWare (macOS: librw through re3's wrappers; Windows: RenderWare 3.
    // The getters are macros there, so the mod implements them: win/vc_win.cpp.)
    void (*RwCameraSetNearClipPlane)(void *camera, float near_plane);
    float (*RwCameraGetFarClipPlane)(void *camera);
    void *(*RwCameraGetFrame)(void *camera);
    const float *(*RwCameraGetViewWindow)(void *camera);
    void *(*RwFrameGetMatrix)(void *frame);
    float *(*RwMatrixGetRight)(void *matrix);
    float *(*RwMatrixGetUp)(void *matrix);
    float *(*RwMatrixGetAt)(void *matrix);
    float *(*RwMatrixGetPos)(void *matrix);
    void (*RwMatrixUpdate)(void *matrix);
    void (*RwFrameUpdateObjects)(void *frame);
    void (*RwFrameOrthoNormalize)(void *frame);
    void *(*RwIm3DTransform)(void *vertices, uint32_t count, void *matrix, uint32_t flags);
    void (*RwIm3DRenderIndexedPrimitive)(int type, uint16_t *indices, int count);
    void (*RwIm3DEnd)();
    int (*RwRenderStateSet)(int state, void *value);
    int (*RwRenderStateGet)(int state, void *value);

    // globals
    uint8_t *TheCamera;
    void **Scene;  // {RpWorld *world; RwCamera *camera}
    uint8_t *Pads;
    void *DMAudio;
    void *MusicManager;
    CEntity **pIgnoreEntity;
    float *ms_fFOV;
    float *ms_fNearClipZ;  // CDraw's copy of the near plane: sprite depths and frustum tests
    float *CloudsCameraRoll, *CloudsHorizonTilt;
    CRGBA *CloudsColourTop, *CloudsColourBottom;
    int *currArea;
    uint8_t *RsGlobal;
    bool *UserPause;
    bool *CodePause;
    float *TimeScale;  // CTimer::ms_fTimeScale; optional (null: replays don't hold the world)
    uint32_t *TimeInMilliseconds;
    uint8_t *ReplayMode;
    bool *CutsceneRunning;     // CCutsceneMgr::ms_running (null if the macOS build lacks it)
    float *AmbientRed, *AmbientGreen, *AmbientBlue;
    float *DirectionalRed, *DirectionalGreen, *DirectionalBlue;
    float *Wind;               // CWeather::Wind: 0.25 sunny, 0.7 cloudy, 1 rain, more in storms
    uint8_t *FireManager;      // gFireManager
    void **VehiclePool;        // CPools::ms_pVehiclePool
    void *AutomobileVtable;    // what a CAutomobile's vptr points at
    void *HeliVtable;          // CHeli (the police and news helicopters)
    uint8_t *Explosions;       // gaExplosion
};
extern Api api;

// --- fields -------------------------------------------------------------------
CMatrix &camera_matrix();       // TheCamera's
void *scene_camera();           // the RwCamera the world renders through
float lod_distance();           // CRenderer's LOD_DISTANCE: 300 m times TheCamera's LOD multiplier
int screen_width();             // RsGlobal: the game's 2D coordinates
int screen_height();
CMatrix *entity_matrix(CEntity *e);
CVector entity_position(CEntity *e);
EntityType type_of(CEntity *e);
void *rw_object(CEntity *e);    // RpClump for peds
// CEntity's flag bits, counted from m_type (macOS +0x60, Windows +0x50; 6 bytes of bit fields)
constexpr uint64_t kUsesCollision = 1ull << 8, kVisible = 1ull << 18, kOffscreen = 1ull << 42;
bool flag(CEntity *e, uint64_t flag);
void set_flag(CEntity *e, uint64_t flag, bool on);
CVector &move_speed(CEntity *physical);
CVector &turn_speed(CEntity *physical);
float &ped_health(CEntity *ped);
// CPed::bIsInTheAir: while set, CPed::IsPedInControl is false.
bool ped_in_air(CEntity *ped);
void set_ped_in_air(CEntity *ped, bool on);
float &ped_rotation(CEntity *ped);  // m_fRotationCur, followed by m_fRotationDest
// CAnimBlendAssociation
float &anim_blend_delta(void *association);
uint16_t &anim_flags(void *association);
constexpr uint16_t kAnimDeleteFadedOut = 0x4;
uint16_t &pad_disabled_controls();  // CPad::DisablePlayerControls of pad 0
constexpr uint16_t kPadDisabledByFpv = 0x8000;  // our bit; scripts use the low ones

// Vehicles
void *vehicle_at(int index);         // the vehicle pool's slot, null when free
int vehicle_pool_size();
bool is_real_heli(CEntity *vehicle);  // a flyable helicopter (CAutomobile with heli handling) or a CHeli
float heli_rotor_speed(CEntity *vehicle);  // 0..0.22 (0.15 flies); CHeli: 0.22 while it exists
// A helicopter's weight the rotor carries, kg. Not m_fMass as it is: a
// CHeli's is 1e8 (so nothing pushes it), and the RC Goblin's handling says
// 100 kg for a toy of a few kilograms.
float heli_lift_mass(CEntity *vehicle);
bool heli_is_rc(CEntity *vehicle);  // the RC Raider and Goblin
float &mass(CEntity *physical);
// Fires (gFireManager) and explosions (gaExplosion)
constexpr int kFireCount = 40, kExplosionCount = 48;
bool fire_at(int index, CVector *pos, bool *on_entity);  // an ongoing fire
struct Explosion {
    int type;
    CVector pos;
    float radius;
    bool active;
};
Explosion explosion_at(int index);
constexpr int kExplosionMolotov = 1;
// The point the AI aims a gun at on a ped (CPedIK, PED_MID: the spine).
CVector aim_point(CEntity *ped);
constexpr uint8_t kSurfaceWater = 19;

bool paused();          // pause menu or code pause
bool replay_playing();
// libfpv replays: holds the game's world still (its slow motion at 0: the game
// keeps a hundredth of a step per frame), or lets it go again.
void hold_world(bool hold);
bool cutscene_running();  // a cutscene (CCutsceneMgr) plays

// Moves the player (or their vehicle) through the entity's own Teleport.
bool teleport(CEntity *entity, CVector pos);

// Turns the entity to face `heading` (radians, 0 north, counter-clockwise),
// upright, where it stands (as CPlaceable::SetHeading).
void set_heading(CEntity *entity, float heading);

}  // namespace vc
