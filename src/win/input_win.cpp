// Windows input for the shared input.cpp: the game window's key messages as
// GLFW key codes (keys.h), its characters for the overlay's text fields, and
// the mouse. Vice City reads the keyboard from its window messages
// (WM_KEYDOWN, ...) and the mouse through DirectInput into CPad, so while the
// overlay has the input the messages are swallowed and CPad's mouse is
// emptied, after its movement moved the overlay's cursor.
#include "input_win.h"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "fpvapi.h"
#include "input.h"
#include "keys.h"
#include "log.h"
#include "paths.h"
#include "render.h"
#include "vc_win.h"

namespace input_win {
namespace {

// Letters and digits by scancode: the key's place on a US keyboard, which is
// what libfpv wants (W/S/A/D stay under the left hand on AZERTY) and what
// GLFW's key codes mean.
int letter_or_digit(unsigned scancode) {
    static const char kRows[][11] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
    static const unsigned kFirst[] = {0x02, 0x10, 0x1E, 0x2C};
    for (int r = 0; r < 4; ++r) {
        unsigned i = scancode - kFirst[r];
        if (scancode >= kFirst[r] && i < std::strlen(kRows[r])) return kRows[r][i];  // GLFW_KEY_A is 'A'
    }
    return -1;
}

int to_glfw(WPARAM vk, LPARAM lp) {
    unsigned scancode = (lp >> 16) & 0xff;
    bool extended = (lp >> 24) & 1;
    if (vk >= 'A' && vk <= 'Z') {
        int key = letter_or_digit(scancode);
        return key >= 0 ? key : int(vk);
    }
    if (vk >= '0' && vk <= '9') {
        int key = letter_or_digit(scancode);
        return key >= 0 ? key : int(vk);
    }
    if (vk >= VK_F1 && vk <= VK_F12) return GLFW_KEY_F1 + int(vk - VK_F1);
    switch (vk) {
        case VK_SPACE: return GLFW_KEY_SPACE;
        case VK_ESCAPE: return GLFW_KEY_ESCAPE;
        case VK_RETURN: return extended ? GLFW_KEY_KP_ENTER : GLFW_KEY_ENTER;
        case VK_TAB: return GLFW_KEY_TAB;
        case VK_BACK: return GLFW_KEY_BACKSPACE;
        case VK_INSERT: return GLFW_KEY_INSERT;
        case VK_DELETE: return GLFW_KEY_DELETE;
        case VK_RIGHT: return GLFW_KEY_RIGHT;
        case VK_LEFT: return GLFW_KEY_LEFT;
        case VK_DOWN: return GLFW_KEY_DOWN;
        case VK_UP: return GLFW_KEY_UP;
        case VK_PRIOR: return GLFW_KEY_PAGE_UP;
        case VK_NEXT: return GLFW_KEY_PAGE_DOWN;
        case VK_HOME: return GLFW_KEY_HOME;
        case VK_END: return GLFW_KEY_END;
        case VK_SHIFT: return scancode == 0x36 ? GLFW_KEY_RIGHT_SHIFT : GLFW_KEY_LEFT_SHIFT;
        case VK_CONTROL: return extended ? GLFW_KEY_RIGHT_CONTROL : GLFW_KEY_LEFT_CONTROL;
        case VK_MENU: return extended ? GLFW_KEY_RIGHT_ALT : GLFW_KEY_LEFT_ALT;
        default: return -1;
    }
}

// A key the game must not see now. Unknown keys go to the game, unless the
// overlay types.
bool key_message(WPARAM vk, LPARAM lp, bool down) {
    int key = to_glfw(vk, lp);
    if (key < 0) return down && input::overlay_has_input();
    bool repeat = down && ((lp >> 30) & 1);
    return !input::on_key(key, repeat ? GLFW_REPEAT : down ? GLFW_PRESS : GLFW_RELEASE);
}

// The overlay's cursor, in back buffer pixels.
float g_cursor_x = -1, g_cursor_y = -1;
bool g_buttons[3];  // libfpv was told these are down
bool g_had_input = false;

}  // namespace

bool on_message(unsigned msg, uintptr_t wp, intptr_t lp) {
    switch (msg) {
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN: return key_message(wp, lp, true);
        case WM_KEYUP:
        case WM_SYSKEYUP: return key_message(wp, lp, false);
        case WM_CHAR: {
            if (!input::overlay_has_input()) return false;
            static wchar_t high = 0;  // UTF-16 surrogate pairs come in two messages
            wchar_t c = wchar_t(wp);
            if (c >= 0xD800 && c < 0xDC00) {
                high = c;
                return true;
            }
            unsigned codepoint = c;
            if (c >= 0xDC00 && c < 0xE000 && high) codepoint = 0x10000 + ((high - 0xD800) << 10) + (c - 0xDC00);
            high = 0;
            input::on_char(codepoint);
            return true;
        }
        case WM_KILLFOCUS: input::on_focus(false); return false;
        case WM_ACTIVATEAPP:
            if (!wp) input::on_focus(false);
            return false;
        default: return false;
    }
}

void on_mouse() {
    vc::win::MouseState &state = vc::win::new_mouse_state();
    bool has_input = input::overlay_has_input();
    if (!has_input) {
        // The overlay closed: nothing stays held in it.
        for (int b = 0; b < 3; ++b)
            if (g_buttons[b]) input::on_mouse_button(b, GLFW_RELEASE), g_buttons[b] = false;
        g_had_input = false;
        return;
    }
    float w = 0, h = 0;
    render::backbuffer_size(&w, &h);
    if (w <= 0 || h <= 0) return;
    if (!g_had_input || g_cursor_x < 0) g_cursor_x = w * 0.5f, g_cursor_y = h * 0.5f;  // from the middle each time
    g_had_input = true;
    g_cursor_x += state.x * vc::win::mouse_sign_x();
    g_cursor_y += state.y * vc::win::mouse_sign_y();
    g_cursor_x = g_cursor_x < 0 ? 0 : g_cursor_x > w - 1 ? w - 1 : g_cursor_x;
    g_cursor_y = g_cursor_y < 0 ? 0 : g_cursor_y > h - 1 ? h - 1 : g_cursor_y;
    input::on_cursor(g_cursor_x, g_cursor_y);
    const bool down[3] = {state.lmb != 0, state.rmb != 0, state.mmb != 0};
    const int glfw[3] = {GLFW_MOUSE_BUTTON_LEFT, GLFW_MOUSE_BUTTON_RIGHT, GLFW_MOUSE_BUTTON_MIDDLE};
    for (int b = 0; b < 3; ++b)
        if (down[b] != g_buttons[b]) input::on_mouse_button(glfw[b], down[b] ? GLFW_PRESS : GLFW_RELEASE), g_buttons[b] = down[b];
    if (state.wheel_up) input::on_scroll(0, 1);
    if (state.wheel_down) input::on_scroll(0, -1);
    // The game sees a still mouse with no buttons.
    std::memset(&state, 0, sizeof state);
}

void scripted_keys() {
    static std::vector<int> queue;
    static size_t next = 0;
    static int frames = 0;
    ++frames;
    if (next >= queue.size()) {
        if (frames % 30) return;
        std::string path = paths::data_dir() + "\\keys.txt";
        FILE *f = std::fopen(path.c_str(), "r");
        if (!f) return;
        queue.clear();
        next = 0;
        static const struct {
            const char *name;
            int key;
        } names[] = {{"enter", GLFW_KEY_ENTER}, {"esc", GLFW_KEY_ESCAPE}, {"up", GLFW_KEY_UP},
                     {"down", GLFW_KEY_DOWN},   {"left", GLFW_KEY_LEFT},  {"right", GLFW_KEY_RIGHT},
                     {"space", GLFW_KEY_SPACE}, {"f7", GLFW_KEY_F7},      {"f8", GLFW_KEY_F8},
                     {"wait", 0}};
        char word[32];
        while (std::fscanf(f, "%31s", word) == 1) {
            int key = -1;
            for (const auto &n : names)
                if (!std::strcmp(word, n.name)) key = n.key;
            if (key < 0 && word[1] == 0 && word[0] >= 'a' && word[0] <= 'z') key = GLFW_KEY_A + (word[0] - 'a');
            if (key >= 0) queue.push_back(key);
        }
        std::fclose(f);
        std::remove(path.c_str());
        Log("keys.txt: %u keys", unsigned(queue.size()));
        frames = 0;
        return;
    }
    // Held for 6 frames, then 12 frames before the next one. The mod sees
    // them; the game doesn't (they don't come through its window).
    int key = queue[next];
    if (frames == 1 && key) input::on_key(key, GLFW_PRESS);
    if (frames == 7 && key) input::on_key(key, GLFW_RELEASE);
    if (frames >= 18) ++next, frames = 0;
}

}  // namespace input_win
