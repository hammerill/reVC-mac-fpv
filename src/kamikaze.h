// libfpv's warhead (FPV_INIT_KAMIKAZE): the game's side of a detonation.
// Asked for only with -DREVC_FPV_KAMIKAZE=ON (local development builds);
// otherwise (fpvapi::kamikaze() false) every call here is a no-op.
#pragma once

#include <libfpv.h>

namespace kamikaze {

// What happens after the blast, as the player set it in the overlay.
struct EndingChoice {
    uint32_t view = FPV_KAMIKAZE_VIEW_SIGNAL_LOST;
    float seconds = 2.0f;  // 0: no view, the "then" at once
    uint32_t then = FPV_KAMIKAZE_THEN_RESPAWN;
};
EndingChoice ending_choice();

// Once libfpv is loaded: tells it which endings the game offers. Game thread.
void init();

// Drops detonations of earlier drones.
void forget_detonations();

// The next detonation, if any.
bool poll(fpv_detonation *out);

// The game's explosion at the detonation point. Game thread.
void explode(const fpv_detonation &d);

}  // namespace kamikaze
