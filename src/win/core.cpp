// libfpv for GTA Vice City (Windows, gta-vc.exe 1.0), powered by libfpv. This
// is libfpv-VC.core.dll; the libfpv-VC.asi loader calls it once per frame,
// right after CGame::Process, and hot-reloads it. The core installs its own
// hooks on the first tick and removes them before it is unloaded.
//
// The hooks are the macOS plugin's (mac/plugin.cpp), placed the Windows way:
// mostly the game's calls redirected (chained to another mod's hook when one
// got there first), a vtable slot, and byte-checked detours where a function
// has many callers.
#include <windows.h>

#include <d3d9.h>

#include "autotest.h"
#include "damage.h"
#include "drone.h"
#include "ear.h"
#include "input_win.h"
#include "log.h"
#include "model.h"
#include "patch.h"
#include "pilot.h"
#include "render.h"
#include "standin.h"
#include "vc.h"
#include "vc_win.h"
#include "video.h"
#include "view.h"

namespace {

using vc::api;
using vc::win::CallSite;
using vc::win::Detour;

using CameraFn = void(__thiscall *)(void *);
using CentreFn = const vc::CVector *(*)(int);
using CentreNoSniperFn = const vc::CVector *(*)();
using LoadCollisionFn = void (*)(const float *);
using BackgroundFn = void (*)(int16_t, int16_t, int16_t, int16_t, int16_t, int16_t, int16_t);
using ScanPolyFn = void (*)(vc::RwV2d *, int, void (*)(void *));
using PedDamageFn = bool(__thiscall *)(vc::CEntity *, vc::CEntity *, int, float, int, uint8_t);
using BulletImpactFn = void(__thiscall *)(void *, vc::CEntity *, vc::CEntity *, vc::CVector *, vc::CVector *,
                                          vc::CColPoint *, float, float);
using EndUpdateFn = void *(*)(void *);

bool g_game_ok = false;  // the loop and the camera are hooked

// What the hooks call in turn: the game, or another mod's hook.
struct Original {
    CameraFn camera_process, borders;
    vc::ThisFn audio_service, radio_name, process_control, update_mouse;
    vc::VoidFn render_scene, render_effects, scan_world, render_horizon, hud_draw, hud_after_fade, messages_display,
        darkel_messages, garage_messages, pickup_text;
    BackgroundFn render_background, render_background2;
    ScanPolyFn scan_poly_priority, scan_poly_main;
    BulletImpactFn bullet_impact1, bullet_impact2;
    EndUpdateFn idle_end_update, frontend_end_update;
    // detours: trampolines
    vc::CoorsFn find_coors;
    CentreFn centre_of_world;
    CentreNoSniperFn centre_no_sniper;
    LoadCollisionFn load_collision;
    PedDamageFn ped_damage;
};
Original g;

vc::CVector g_centre;     // what the centre-of-world queries return in flight
bool g_scanning = false;  // inside CRenderer::ScanWorld

// CGame::Process -> CCamera::Process: the game built its camera; in flight ours replaces it.
void __thiscall camera_process_hook(void *camera) {
    g.camera_process(camera);
    drone::camera();
}

// RenderScene: the world is drawn, the drone model and the pilot's radio go in with it.
void render_scene_hook() {
    g.render_scene();
    model::draw();
    pilot::draw_radio();
}

// CRenderer::ScanWorld gathers what this frame draws: Tommy goes home for
// the render passes first, and the sectors come from the whole frustum.
void scan_world_hook() {
    pilot::render_begin();
    g_scanning = true;
    g.scan_world();
    g_scanning = false;
}
void scan_poly(ScanPolyFn original, vc::RwV2d *poly, int count, void (*scan)(void *)) {
    vc::RwV2d outline[5];
    int n = g_scanning && count == 3 ? view::sector_polygon(poly, scan == api.ScanSectorList_Priority, outline) : 0;
    if (n) return original(outline, n, scan);
    original(poly, count, scan);
}
void scan_poly_priority_hook(vc::RwV2d *poly, int count, void (*scan)(void *)) {
    scan_poly(g.scan_poly_priority, poly, count, scan);
}
void scan_poly_main_hook(vc::RwV2d *poly, int count, void (*scan)(void *)) {
    scan_poly(g.scan_poly_main, poly, count, scan);
}

// RenderEffects: the last of the world's passes; Tommy back to the drone.
void render_effects_hook() {
    g.render_effects();
    pilot::render_end();
}

// The sky, for a camera that may be rolled or upside down.
void render_background_hook(int16_t tr, int16_t tg, int16_t tb, int16_t br, int16_t bg, int16_t bb, int16_t a) {
    if (!view::sky(tr, tg, tb, br, bg, bb, a)) g.render_background(tr, tg, tb, br, bg, bb, a);
}
void render_background2_hook(int16_t tr, int16_t tg, int16_t tb, int16_t br, int16_t bg, int16_t bb, int16_t a) {
    if (!view::sky(tr, tg, tb, br, bg, bb, a)) g.render_background2(tr, tg, tb, br, bg, bb, a);
}
void render_horizon_hook() {
    if (!view::skip_horizon()) g.render_horizon();
}

// Tommy standing in at the drone: frozen (no gravity, no tasks) and unhurt
// by whatever goes for him there (fists, bullets, cars, blasts, fire).
void __thiscall process_control_hook(void *ped) {
    auto *e = static_cast<vc::CEntity *>(ped);
    if (standin::standing_in(e)) {
        vc::move_speed(e) = vc::turn_speed(e) = {0, 0, 0};
        return;
    }
    g.process_control(ped);
}
// What hurts him there hurts the drone: its props break instead.
bool __thiscall ped_damage_hook(vc::CEntity *ped, vc::CEntity *by, int weapon, float damage, int piece,
                                uint8_t direction) {
    if (standin::standing_in(ped)) {
        static int reported = 0;
        if (reported++ < 20)
            Log("standin: Tommy hit at the drone (weapon %d, %.1f damage), onto the props", weapon, damage);
        damage::stand_in_hit(damage);
        return false;
    }
    return g.ped_damage(ped, by, weapon, damage, piece, direction);
}

// Every instant-hit bullet and pellet, from the muzzle to where it stopped:
// the drone isn't in the game's collision, so its props and body are tested
// here. A bullet stops at what it hit: nothing behind a wall is hit.
void bullet_impact(BulletImpactFn original, void *weapon, vc::CEntity *shooter, vc::CEntity *victim,
                   vc::CVector *source, vc::CVector *target, vc::CColPoint *point, float ahead_x, float ahead_y) {
    if (drone::active() && source && target) {
        vc::CVector to = *target;
        auto d2 = [&](const vc::CVector &p) {
            float x = p.x - source->x, y = p.y - source->y, z = p.z - source->z;
            return x * x + y * y + z * z;
        };
        if (victim && point && d2(point->point) < d2(to)) to = point->point;
        damage::shot(shooter, *source, to);
    }
    original(weapon, shooter, victim, source, target, point, ahead_x, ahead_y);
}
void __thiscall bullet_impact1_hook(void *weapon, vc::CEntity *shooter, vc::CEntity *victim, vc::CVector *source,
                                    vc::CVector *target, vc::CColPoint *point, float ahead_x, float ahead_y) {
    bullet_impact(g.bullet_impact1, weapon, shooter, victim, source, target, point, ahead_x, ahead_y);
}
void __thiscall bullet_impact2_hook(void *weapon, vc::CEntity *shooter, vc::CEntity *victim, vc::CVector *source,
                                    vc::CVector *target, vc::CColPoint *point, float ahead_x, float ahead_y) {
    bullet_impact(g.bullet_impact2, weapon, shooter, victim, source, target, point, ahead_x, ahead_y);
}

// The game's sounds, heard from the pilot while libfpv hears the drone from him.
void __thiscall audio_service_hook(void *dmaudio) {
    ear::begin_service();
    g.audio_service(dmaudio);
    ear::end_service();
}

// The HUD, radar, radio station name and pickup text would cover the FPV
// feed; with the pilot's OSD disable switch on, every message goes too.
void hud_draw_hook() {
    if (!drone::hide_hud()) g.hud_draw();
}
void __thiscall radio_name_hook(void *music_manager) {
    if (!drone::hide_hud()) g.radio_name(music_manager);
}
void pickup_text_hook() {
    if (!drone::hide_hud()) g.pickup_text();
}
// A cutscene's black bars, over the drone's picture.
void __thiscall borders_hook(void *camera) {
    if (!drone::hide_borders()) g.borders(camera);
}
void hud_after_fade_hook() {
    if (!drone::hide_text()) g.hud_after_fade();
}
void messages_display_hook() {
    if (!drone::hide_text()) g.messages_display();
}
void darkel_messages_hook() {
    if (!drone::hide_text()) g.darkel_messages();
}
void garage_messages_hook() {
    if (!drone::hide_text()) g.garage_messages();
}

// Collision streams in around the drone, and stays at Tommy's spot as the
// second point, as for VC's own RC toys. In the pilot view (F) the other way
// round: around Tommy, the drone second.
void load_collision_hook(const float *pos) {
    vc::CVector d, home;
    if (!drone::drone_position(&d)) return g.load_collision(pos);
    if (drone::pilot_view()) {
        float second[2] = {d.x, d.y};
        api.AddCollisionNeededAtPosn(second);
        return g.load_collision(pos);
    }
    if (drone::pilot_position(&home)) {
        float second[2] = {home.x, home.y};
        api.AddCollisionNeededAtPosn(second);
    }
    float at[2] = {d.x, d.y};
    g.load_collision(at);
}

// Zones, streaming, pickups' respawns, police: "the player" is at the drone
// while Tommy stands in (or the queries follow it from his vehicle).
vc::CVector find_coors_hook() VC_AGGREGATE_RETURN;
vc::CVector find_coors_hook() {
    vc::CVector p;
    if (standin::coors(&p)) return p;
    return g.find_coors();
}

// Peds and traffic are created and removed around the drone (around Tommy
// in the pilot view, where he is the player again).
const vc::CVector *centre_of_world_hook(int player) {
    if (drone::flying_view() && drone::drone_position(&g_centre)) return &g_centre;
    return g.centre_of_world(player);
}
const vc::CVector *centre_no_sniper_hook() {
    if (drone::flying_view() && drone::drone_position(&g_centre)) return &g_centre;
    return g.centre_no_sniper();
}

// CPad::UpdatePads -> CPad::UpdateMouse: the overlay takes the mouse.
void __thiscall update_mouse_hook(void *pad) {
    g.update_mouse(pad);
    if (g_game_ok) input_win::on_mouse();
}

// The frame is finished (HUD, fades, menus): the video feed, OSD and overlay
// go over it, before RenderWare ends the camera's update.
void *end_update(EndUpdateFn original, void *camera, bool in_game) {
    if (g_game_ok)
        if (IDirect3DDevice9 *dev = vc::win::d3d_device()) {
            if (in_game)
                if (void *cam = vc::scene_camera())
                    if (const float *vw = api.RwCameraGetViewWindow(cam)) drone::observe_view_window(vw[1]);
            render::frame(dev, in_game);
        }
    return original(camera);
}
void *idle_end_update_hook(void *camera) { return end_update(g.idle_end_update, camera, true); }
void *frontend_end_update_hook(void *camera) { return end_update(g.frontend_end_update, camera, false); }

template <typename T, typename H>
void redirect(T &original, const CallSite &at, H *hook) {
    original = reinterpret_cast<T>(patch::redirect_call(at.site, at.fn, reinterpret_cast<void *>(hook)));
}

template <typename T, typename H>
void detour(T &original, const Detour &at, H *hook) {
    original = reinterpret_cast<T>(patch::detour(at.fn, at.bytes, at.len, reinterpret_cast<void *>(hook)));
}

void install_hooks() {
    std::string error;
    if (!vc::init(error)) {
        Log("%s", error.c_str());
        Log("the FPV drone is off");
        return;
    }
    namespace w = vc::win;
    redirect(g.camera_process, w::kGameCameraProcess, &camera_process_hook);
    redirect(g.audio_service, w::kIdleAudioService, &audio_service_hook);
    redirect(g.render_scene, w::kIdleRenderScene, &render_scene_hook);
    redirect(g.render_effects, w::kIdleRenderEffects, &render_effects_hook);
    redirect(g.render_background, w::kIdleCloudsBackground, &render_background_hook);
    redirect(g.render_background2, w::kIdleCloudsBackground2, &render_background2_hook);
    redirect(g.render_horizon, w::kSceneHorizon, &render_horizon_hook);
    redirect(g.scan_world, w::kRenderListScanWorld, &scan_world_hook);
    redirect(g.scan_poly_priority, w::kScanWorldPolyPriority, &scan_poly_priority_hook);
    redirect(g.scan_poly_main, w::kScanWorldPolyMain, &scan_poly_main_hook);
    redirect(g.pickup_text, w::kRender2dPickupText, &pickup_text_hook);
    redirect(g.radio_name, w::kRender2dRadioName, &radio_name_hook);
    redirect(g.borders, w::kRender2dBorders, &borders_hook);
    redirect(g.hud_draw, w::kRender2dHud, &hud_draw_hook);
    redirect(g.messages_display, w::kRender2dMessages, &messages_display_hook);
    redirect(g.darkel_messages, w::kRender2dDarkel, &darkel_messages_hook);
    redirect(g.garage_messages, w::kRender2dGarages, &garage_messages_hook);
    redirect(g.hud_after_fade, w::kIdleHudAfterFade, &hud_after_fade_hook);
    redirect(g.idle_end_update, w::kIdleEndUpdate, &idle_end_update_hook);
    redirect(g.frontend_end_update, w::kFrontendEndUpdate, &frontend_end_update_hook);
    redirect(g.bullet_impact1, w::kBulletImpact1, &bullet_impact1_hook);
    redirect(g.bullet_impact2, w::kBulletImpact2, &bullet_impact2_hook);
    redirect(g.update_mouse, w::kUpdatePadsMouse, &update_mouse_hook);
    g.process_control = reinterpret_cast<vc::ThisFn>(patch::replace_pointer(
        w::kPlayerPedProcessControlSlot, w::kPlayerPedProcessControl, reinterpret_cast<void *>(&process_control_hook)));
    detour(g.find_coors, w::kFindPlayerCoors, &find_coors_hook);
    detour(g.centre_of_world, w::kCentreOfWorld, &centre_of_world_hook);
    detour(g.centre_no_sniper, w::kCentreNoSniper, &centre_no_sniper_hook);
    detour(g.load_collision, w::kLoadCollision, &load_collision_hook);
    detour(g.ped_damage, w::kPedInflictDamage, &ped_damage_hook);

    // The loop is the loader's; the camera is essential, the rest only hide,
    // draw or stream things. The stand-in needs all of its hooks, or Tommy
    // could fall or get hurt at the drone.
    g_game_ok = g.camera_process != nullptr;
    standin::set_available(g.find_coors && g.process_control && g.ped_damage && g.scan_world && g.render_effects);
    Log("hooks: camera %d scene %d hud %d/%d/%d text %d/%d/%d/%d streaming %d/%d/%d/%d sky %d/%d/%d scan %d/%d/%d "
        "effects %d standin %d/%d ear %d bullets %d/%d frame %d/%d mouse %d bars %d",
        !!g.camera_process, !!g.render_scene, !!g.hud_draw, !!g.radio_name, !!g.pickup_text, !!g.hud_after_fade,
        !!g.messages_display, !!g.darkel_messages, !!g.garage_messages, !!g.load_collision, !!g.centre_of_world,
        !!g.centre_no_sniper, !!g.find_coors, !!g.render_background, !!g.render_background2, !!g.render_horizon,
        !!g.scan_world, !!g.scan_poly_priority, !!g.scan_poly_main, !!g.render_effects, !!g.process_control,
        !!g.ped_damage, !!g.audio_service, !!g.bullet_impact1, !!g.bullet_impact2, !!g.idle_end_update,
        !!g.frontend_end_update, !!g.update_mouse, !!g.borders);
    if (!g_game_ok) Log("the FPV drone is off");
}

void ensure_hooks() {
    static bool installed = false;
    if (installed) return;
    installed = true;
    install_hooks();
}

// Before this frame renders: a device RenderWare is about to reset must not
// hold our textures.
void check_device() {
    if (IDirect3DDevice9 *dev = vc::win::d3d_device()) render::check_device(dev);
}

}  // namespace

// Right after CGame::Process: keys, the session, the autotest.
extern "C" __declspec(dllexport) void revc_fpv_core_tick() {
    static bool first = true;
    if (first) {
        first = false;
        Log("first game tick");
    }
    ensure_hooks();
    if (!g_game_ok) return;
    check_device();
    input_win::scripted_keys();
    drone::tick();
    autotest::tick();
}

// The menus' frame: the hooks (the overlay works there too) and the device.
extern "C" __declspec(dllexport) void revc_fpv_core_menu_tick() {
    ensure_hooks();
    if (g_game_ok) check_device();
}

// The game window's messages, before the game's own window procedure.
extern "C" __declspec(dllexport) int revc_fpv_core_wndproc(HWND, UINT msg, WPARAM wp, LPARAM lp) {
    if (!g_game_ok) return 0;
    if (msg == WM_DESTROY) {
        drone::shutdown();
        render::release();
        return 0;
    }
    return input_win::on_message(msg, wp, lp) ? 1 : 0;
}

// Called before the loader unloads this core: leave nothing pointing into it.
extern "C" __declspec(dllexport) void revc_fpv_core_unload() {
    drone::shutdown();
    ear::clear();  // the audio code reads our fake listener while it is on
    render::release();
    video::shutdown();  // the shader compile thread runs our code
    patch::restore_all();
    Log("core unloaded");
}
