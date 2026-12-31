// The game's fields, through the offsets in vc_offsets.h. Shared by both
// platforms; init() and Api's addresses are in mac/vc_mac.cpp and win/vc_win.cpp.
#include "vc.h"

#include <cmath>

#include "log.h"
#include "vc_offsets.h"

namespace vc {

Api api;

namespace {

template <typename T>
T &field(void *base, size_t offset) {
    return *reinterpret_cast<T *>(static_cast<uint8_t *>(base) + offset);
}

int bit_index(uint64_t bit) {
    int i = 0;
    while (i < 63 && !(bit >> i & 1)) ++i;
    return i;
}

}  // namespace

CMatrix &camera_matrix() { return field<CMatrix>(api.TheCamera, off::CameraMatrix); }

void *scene_camera() { return api.Scene[off::SceneCamera]; }

float lod_distance() {
#if defined(_WIN32)
    return 300.0f;  // the PC game's ScanWorld has no multiplier (re3's FIX_BUGS adds one)
#else
    return 300.0f * field<float>(api.TheCamera, off::CameraLodMultiplier);
#endif
}

int screen_width() { return field<int32_t>(api.RsGlobal, off::RsGlobalWidth); }

int screen_height() { return field<int32_t>(api.RsGlobal, off::RsGlobalWidth + 4); }

CMatrix *entity_matrix(CEntity *e) { return &field<CMatrix>(e, off::EntityMatrix); }

CVector entity_position(CEntity *e) { return entity_matrix(e)->pos; }

EntityType type_of(CEntity *e) { return EntityType(field<uint8_t>(e, off::EntityType) & 7); }

void *rw_object(CEntity *e) { return field<void *>(e, off::EntityRwObject); }

// The flags are bytes (6 of them): touch only the byte that holds the bit.
bool flag(CEntity *e, uint64_t bit) {
    int i = bit_index(bit);
    return field<uint8_t>(e, off::EntityFlags + i / 8) & (1u << (i % 8));
}

void set_flag(CEntity *e, uint64_t bit, bool on) {
    int i = bit_index(bit);
    uint8_t &b = field<uint8_t>(e, off::EntityFlags + i / 8);
    b = on ? uint8_t(b | 1u << (i % 8)) : uint8_t(b & ~(1u << (i % 8)));
}

CVector &move_speed(CEntity *physical) { return field<CVector>(physical, off::PhysicalMoveSpeed); }

CVector &turn_speed(CEntity *physical) { return field<CVector>(physical, off::PhysicalTurnSpeed); }

float &anim_blend_delta(void *association) { return field<float>(association, off::AnimBlendDelta); }

uint16_t &anim_flags(void *association) { return field<uint16_t>(association, off::AnimFlags); }

float &ped_health(CEntity *ped) { return field<float>(ped, off::PedHealth); }

// Bit 11 of the flags: only its byte is touched.
bool ped_in_air(CEntity *ped) { return field<uint8_t>(ped, off::PedFlags + 1) & 0x08; }

void set_ped_in_air(CEntity *ped, bool on) {
    uint8_t &b = field<uint8_t>(ped, off::PedFlags + 1);
    b = on ? uint8_t(b | 0x08) : uint8_t(b & ~0x08);
}

float &ped_rotation(CEntity *ped) { return field<float>(ped, off::PedRotationCur); }

uint16_t &pad_disabled_controls() { return field<uint16_t>(api.Pads, off::PadDisablePlayerControls); }

void *vehicle_at(int index) {
    void *pool = *api.VehiclePool;
    if (!pool || index < 0 || index >= field<int32_t>(pool, off::PoolSize)) return nullptr;
    if (field<uint8_t *>(pool, off::PoolFlags)[index] & 0x80) return nullptr;  // free
    return field<uint8_t *>(pool, off::PoolEntries) + size_t(index) * off::VehicleSize;
}

int vehicle_pool_size() {
    void *pool = *api.VehiclePool;
    return pool ? field<int32_t>(pool, off::PoolSize) : 0;
}

bool is_real_heli(CEntity *v) {
    void *vptr = *reinterpret_cast<void **>(v);
    if (vptr == api.HeliVtable) return true;
    if (vptr != api.AutomobileVtable) return false;
    uint8_t *handling = field<uint8_t *>(v, off::VehicleHandling);
    return handling && (field<uint32_t>(handling, off::HandlingFlags) & off::HandlingIsHeli);
}

float heli_rotor_speed(CEntity *v) {
    if (*reinterpret_cast<void **>(v) == api.HeliVtable) return 0.22f;  // they only exist flying
    return field<float>(v, off::AutomobileRotorSpeed);
}

bool heli_is_rc(CEntity *v) {
    return *reinterpret_cast<void **>(v) != api.HeliVtable && field<float>(v, off::PhysicalMass) <= 150.0f;
}

float heli_lift_mass(CEntity *v) {
    if (*reinterpret_cast<void **>(v) == api.HeliVtable) return 4500.0f;  // a police Maverick (handling.cfg POLMAV)
    if (heli_is_rc(v)) return 3.0f;
    float m = field<float>(v, off::PhysicalMass);
    return m > 0 ? (m < 10000.0f ? m : 10000.0f) : 0.0f;  // the Hunter is the heaviest, 10 t
}

float &mass(CEntity *physical) { return field<float>(physical, off::PhysicalMass); }

bool fire_at(int index, CVector *pos, bool *on_entity) {
    uint8_t *fire = api.FireManager + off::Fires + size_t(index) * off::FireSize;
    if (!field<uint8_t>(fire, off::FireOngoing)) return false;
    *pos = field<CVector>(fire, off::FirePos);
    *on_entity = field<void *>(fire, off::FireEntity) != nullptr;
    return true;
}

Explosion explosion_at(int index) {
    uint8_t *e = api.Explosions + size_t(index) * off::ExplosionSize;
    return {field<int32_t>(e, off::ExplosionType), field<CVector>(e, off::ExplosionPos),
            field<float>(e, off::ExplosionRadius), field<uint8_t>(e, off::ExplosionIteration) != 0};
}

CVector aim_point(CEntity *ped) {
    CVector p{};
    api.GetComponentPosition(static_cast<uint8_t *>(static_cast<void *>(ped)) + off::PedIK, p, 1);  // PED_MID
    return p;
}

bool paused() { return *api.UserPause || *api.CodePause; }

bool replay_playing() { return *api.ReplayMode == 1; }

void hold_world(bool hold) {
    static bool held = false;
    static float saved = 1.0f;
    if (!api.TimeScale || hold == held) return;
    if (hold) {
        float scale = *api.TimeScale;
        if (!(scale >= 0.05f && scale <= 10.0f)) {  // not the time scale we know: leave it alone
            Log("vc: time scale reads %g, the world isn't held for the replay", double(scale));
            return;
        }
        saved = scale;
        *api.TimeScale = 0.0f;
    } else {
        *api.TimeScale = saved;
    }
    held = hold;
    Log("vc: world %s", hold ? "held for a replay" : "going again");
}

bool cutscene_running() { return api.CutsceneRunning && *api.CutsceneRunning; }

bool teleport(CEntity *entity, CVector pos) {
    // Teleport() is virtual. Only call it if the slot holds one of the
    // implementations we know.
    Api::TeleportFn fn = (*reinterpret_cast<Api::TeleportFn **>(entity))[off::TeleportSlot];
    for (Api::TeleportFn known : api.TeleportFns)
        if (known == fn) {
            fn(entity, pos);
            return true;
        }
    return false;
}

void set_heading(CEntity *entity, float heading) {
    CMatrix &m = *entity_matrix(entity);
    float c = std::cos(heading), s = std::sin(heading);
    m.right = {c, s, 0};
    m.forward = {-s, c, 0};
    m.up = {0, 0, 1};
}

}  // namespace vc
