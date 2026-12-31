// Struct field offsets in the game's executable, for vc.cpp's accessors. Each
// one is re-checked against an instruction that uses it when the mod starts:
// mac/vc_mac.cpp's and win/vc_win.cpp's kChecks.
#pragma once

#include <cstddef>
#include <cstdint>

namespace vc {
namespace off {

#if defined(_WIN32)
// gta-vc.exe 1.0 (x86): CPlaceable is a CMatrix (with an attachment pointer,
// 0x48 bytes); CEntity's vtable comes before it, CCamera has none.
constexpr size_t CameraMatrix = 0x00;
constexpr size_t EntityMatrix = 0x04;
constexpr size_t EntityType = 0x50;  // low 3 bits: type, high 5: status
constexpr size_t PedFlags = 0x14C;  // bIsStanding is bit 0
constexpr size_t PedHealth = 0x354;
constexpr size_t PedRotationCur = 0x374;  // m_fRotationDest follows
constexpr size_t PadDisablePlayerControls = 0xF0;
constexpr size_t SceneCamera = 1;  // Scene.camera, in pointers
constexpr size_t RsGlobalWidth = 0xC;  // height follows
constexpr size_t EntityRwObject = 0x4C;
constexpr size_t EntityFlags = 0x50;  // m_type, m_status, flagsA..E: 48 bits
constexpr size_t PhysicalMoveSpeed = 0x70;
constexpr size_t PhysicalTurnSpeed = 0x7C;
constexpr size_t AnimBlendDelta = 0x1C;
constexpr size_t AnimFlags = 0x2E;
constexpr size_t PedIK = 0x210;
constexpr size_t VehicleHandling = 0x120;
constexpr size_t HandlingFlags = 0xCC;
constexpr uint32_t HandlingIsHeli = 0x20000;
constexpr size_t PhysicalMass = 0xB8;
constexpr size_t AutomobileRotorSpeed = 0x4F4;  // m_aWheelSpeed[1]
constexpr size_t PoolEntries = 0x0, PoolFlags = 0x4, PoolSize = 0x8;
constexpr size_t VehicleSize = 0x5DC;  // a vehicle pool entry
constexpr size_t Fires = 0x4, FireSize = 0x30, FireOngoing = 0x0, FirePos = 0x4, FireEntity = 0x10;
constexpr size_t ExplosionSize = 0x38, ExplosionType = 0x0, ExplosionPos = 0x4, ExplosionRadius = 0x10,
                 ExplosionIteration = 0x24;
constexpr int TeleportSlot = 11;  // CEntity's vtable
#else
// reVC for macOS (arm64)
constexpr size_t CameraMatrix = 0x00;  // CPlaceable has no vtable: its CMatrix comes first
constexpr size_t EntityMatrix = 0x08;
constexpr size_t EntityType = 0x60;    // low 3 bits: type, high 5: status
constexpr size_t PedFlags = 0x188;  // bIsStanding is bit 0
constexpr size_t PedHealth = 0x44C;
constexpr size_t PedRotationCur = 0x46C;  // m_fRotationDest follows
constexpr size_t PadDisablePlayerControls = 0xF0;
constexpr size_t SceneCamera = 1;  // Scene.camera, in pointers
constexpr size_t CameraLodMultiplier = 0xF8;
constexpr size_t RsGlobalWidth = 0x8;  // height follows
constexpr size_t EntityRwObject = 0x58;
constexpr size_t EntityFlags = 0x60;  // m_type, m_status, flagsA..E: 48 bits
constexpr size_t PhysicalMoveSpeed = 0x84;
constexpr size_t PhysicalTurnSpeed = 0x90;
constexpr size_t AnimBlendDelta = 0x2C;
constexpr size_t AnimFlags = 0x3E;
constexpr size_t PedIK = 0x2C0;
constexpr size_t VehicleHandling = 0x160;
constexpr size_t HandlingFlags = 0xCC;
constexpr uint32_t HandlingIsHeli = 0x20000;
constexpr size_t PhysicalMass = 0xD0;
constexpr size_t AutomobileRotorSpeed = 0x5F0;  // m_aWheelSpeed[1]
constexpr size_t PoolEntries = 0x0, PoolFlags = 0x8, PoolSize = 0x10;
constexpr size_t VehicleSize = 0x6F0;  // a vehicle pool entry
constexpr size_t Fires = 0x8, FireSize = 0x38, FireOngoing = 0x0, FirePos = 0x4, FireEntity = 0x10;
constexpr size_t ExplosionSize = 0x40, ExplosionType = 0x0, ExplosionPos = 0x4, ExplosionRadius = 0x10,
                 ExplosionIteration = 0x2C;
constexpr int TeleportSlot = 12;  // CEntity's vtable (two destructor slots before it)
#endif

}  // namespace off
}  // namespace vc
