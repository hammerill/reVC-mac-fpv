// The autotest launches the drone, arms it in angle mode through injected
// channels, climbs, flies forward, and saves a screenshot from each camera
// (the mod's data folder: paths.h), logging the drone's state as it goes. Then it lands the
// session (F7) and leaves the game as it was. A file reading "at x y z"
// first moves Tommy there and gives the city 3 s to stream in. One reading
// "replay" launches a drone, leaves it on the ground and plays the last
// flight saved, with a screenshot in each view and from the free camera.
#include "autotest.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>

#include "drone.h"
#include "fpvapi.h"
#include "log.h"
#include "paths.h"
#include "vc.h"

namespace autotest {
namespace {

using Clock = std::chrono::steady_clock;

bool g_running = false;
bool g_waiting = false;  // after an "at" teleport, before the launch
Clock::time_point g_start;
int g_step = 0;
bool g_replay = false;  // the "replay" test

void shot() {
    std::string path = paths::data_dir() + "/shot.txt";
    if (FILE *f = std::fopen(path.c_str(), "w")) std::fclose(f);
}

void channels(float roll, float pitch, float throttle, float yaw, bool arm) {
    float c[FPV_CHANNEL_COUNT] = {};
    c[0] = roll, c[1] = pitch, c[2] = throttle, c[3] = yaw;
    for (int i = 4; i < FPV_CHANNEL_COUNT; ++i) c[i] = -1;
    c[4] = arm ? 1 : -1;  // AUX1 arm
    c[5] = 1;             // AUX2 angle mode
    drone::inject_channels(c, FPV_CHANNEL_COUNT);
}

// The player's choice of a replay's camera, put back after the free one.
fpv_replay_options g_replay_choice{};
void replay_camera(bool free) {
    auto &fpv = fpvapi::fpv;
    if (free) {
        g_replay_choice.struct_size = sizeof g_replay_choice;
        fpv.fpv_replay_options_defaults(&g_replay_choice);
    }
    fpv_replay_options o = g_replay_choice;
    if (free) o.camera = FPV_CAMERA_FREE;
    fpv.fpv_replay_set_options(&o);
}

struct Event { float at; const char *what; };

}  // namespace

void tick() {
    if (!g_running && !g_waiting) {
        static int counter = 0;
        if (++counter % 30) return;
        std::string trigger = paths::data_dir() + "/autotest.txt";
        if (!vc::api.FindPlayerPed() || vc::paused()) return;
        FILE *f = std::fopen(trigger.c_str(), "r");
        if (!f) return;
        vc::CVector at{};
        char text[128] = {};
        size_t size = std::fread(text, 1, sizeof text - 1, f);
        text[size] = 0;
        bool teleport = std::sscanf(text, " at %f %f %f", &at.x, &at.y, &at.z) == 3;
        g_replay = std::strstr(text, "replay") != nullptr;
        std::fclose(f);
        std::remove(trigger.c_str());
        if (drone::active()) drone::toggle();
        if (teleport) {
            Log("autotest: Tommy to %.2f %.2f %.2f, outdoors", at.x, at.y, at.z);
            // As the script command SET_AREA_VISIBLE 0: leave any interior.
            *vc::api.currArea = 0;
            vc::api.RemoveBuildingsNotInArea(0);
            vc::api.LoadScene(at);
            vc::teleport(vc::api.FindPlayerPed(), at);
            g_waiting = true;
            g_start = Clock::now();
            return;
        }
        g_waiting = true;
        g_start = Clock::now() - std::chrono::seconds(3);
    }
    if (g_waiting) {
        if (Clock::now() - g_start < std::chrono::seconds(3)) return;
        g_waiting = false;
        Log("autotest: start");
        drone::toggle();
        if (!drone::active()) {
            Log("autotest: the drone didn't launch");
            return;
        }
        g_running = true;
        g_start = Clock::now();
        g_step = 0;
        return;
    }
    if (!drone::active()) {
        Log("autotest: the flight ended early");
        g_running = false;
        return;
    }
    float t = std::chrono::duration<float>(Clock::now() - g_start).count();
    if (g_replay) channels(0, 0, -1, 0, false);
    else if (t < 1.5f) channels(0, 0, -1, 0, false);
    else if (t < 3.0f) channels(0, 0, -1, 0, true);
    else if (t < 6.0f) channels(0, 0, -0.35f, 0, true);  // climb
    else if (t < 10.0f) channels(0, 0.25f, -0.5f, 0, true);  // forward
    else channels(0, 0, -0.56f, 0, true);  // hover
    static const Event flight[] = {{2.5f, "shot"}, {8.0f, "shot"}, {10.5f, "camera"}, {11.5f, "shot"},
                                   {12.5f, "camera"}, {13.5f, "shot"}, {14.5f, "camera"}, {15.5f, "end"}, {1e9f, ""}};
    static const Event replay[] = {{4, "play"}, {11, "shot"}, {11.5f, "camera"}, {12.5f, "shot"}, {13, "camera"},
                                   {14, "shot"}, {14.5f, "camera"}, {15, "free"}, {16, "shot"}, {16.5f, "goggles"},
                                   {17, "stop"}, {18, "shot"}, {19, "end"}, {1e9f, ""}};
    const Event *events = g_replay ? replay : flight;
    while (t >= events[g_step].at) {
        std::string what = events[g_step++].what;
        vc::CVector p{};
        drone::drone_position(&p);
        Log("autotest: %.1f s %s, drone at %.2f %.2f %.2f, game clock %u ms", t, what.c_str(), p.x, p.y, p.z,
            unsigned(*vc::api.TimeInMilliseconds));
        if (g_replay && fpvapi::fpv.fpv_replay_get_state) {
            fpv_replay_state rs{};
            rs.struct_size = sizeof rs;
            if (fpvapi::fpv.fpv_replay_get_state(&rs) == FPV_OK && rs.playing)
                Log("autotest: the replay is at %.1f of %.1f s", rs.time, rs.duration);
        }
        if (what == "shot") shot();
        else if (what == "camera") drone::cycle_view();
        else if (what == "free") replay_camera(true);
        else if (what == "goggles") replay_camera(false);
        else if (what == "play") {
            auto &fpv = fpvapi::fpv;
            if (!fpv.fpv_replay_play || !fpv.fpv_replay_stop || !fpv.fpv_replay_get_state ||
                !fpv.fpv_replay_options_defaults || !fpv.fpv_replay_set_options) {
                Log("autotest: this libfpv has no replays");
                drone::toggle();
                g_running = false;
                return;
            }
            Log("autotest: fpv_replay_play: %s", fpv.fpv_result_string(fpv.fpv_replay_play(nullptr)));
        } else if (what == "stop") fpvapi::fpv.fpv_replay_stop();
        else if (what == "end") {
            drone::toggle();
            g_running = false;
            Log("autotest: done");
        }
    }
}

}  // namespace autotest
