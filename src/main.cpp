// Luminous Rabbit — PSP Launcher & Digital Museum shell (480x272)
// For Yosuga no Sora (PC, KiriKiri 2). Contains NO game assets.

#include "font8x8.h"
#include "logo_data.h"
#include "vn_engine.hpp"

#include <SDL2/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#ifdef __PSP__
#include <pspctrl.h>
#include <pspkernel.h>
#include <psppower.h>
#endif

namespace {

constexpr int kScreenW = 480;
constexpr int kScreenH = 272;
constexpr const char *kVersion = "0.2.0";

struct Color {
    std::uint8_t r, g, b, a;
};

constexpr Color kBgTop{11, 16, 36, 255};
constexpr Color kBgBottom{22, 18, 46, 255};
constexpr Color kText{242, 245, 255, 255};
constexpr Color kMuted{166, 178, 212, 255};
constexpr Color kAccent{120, 198, 255, 255};
constexpr Color kLavender{196, 152, 255, 255};
constexpr Color kGold{255, 224, 130, 255};
constexpr Color kWarn{255, 132, 112, 255};

enum class Screen { Main, Playing, Museum, Room, PlayNotice, Settings };

struct Star {
    float x, y, phase, speed;
    std::uint8_t size;
};

struct RoomInfo {
    const char *title;
    const char *subtitle;
    Color accent;
    const char *body[8];
    int line_count;
};

static const RoomInfo kRooms[] = {
    {
        "History",
        "Origin & PSP port notes",
        {120, 198, 255, 255},
        {
            "Luminous Rabbit brings Yosuga no Sora (PC, Sphere)",
            "to PlayStation Portable as a native homebrew engine.",
            "",
            "The PC release runs on KiriKiri 2 (TVP / KAG).",
            "This project converts your local .xp3 archives into",
            "compact PSP-ready scripts, images, and audio.",
            "",
            "Content notice: 18+ / NSFW & sensitive themes.",
        },
        8,
    },
    {
        "Music & SFX",
        "Local BGM & voice index",
        {196, 152, 255, 255},
        {
            "Audio source on your PC copy:",
            "  parts.xp3  ->  142 Ogg Vorbis tracks & SFX",
            "  voice.xp3  ->  17,555 Ogg Vorbis voice lines",
            "  patch.xp3  ->  1 Ogg track",
            "",
            "Status: awaiting local conversion to",
            "  ms0:/PSP/GAME/LuminousRabbit/data/audio/",
        },
        7,
    },
    {
        "Gallery",
        "Backgrounds, CGs & sprites",
        {255, 224, 130, 255},
        {
            "Graphics source on your PC copy:",
            "  parts.xp3  ->  1,264 TLG + 57 PNG (BG & UI)",
            "  char.xp3   ->  1,745 TLG (character sprites)",
            "  event.xp3  ->  228 TLG (event CGs)",
            "  patch.xp3  ->  384 TLG (override art)",
            "",
            "Target: decoded & resized to 480x272 for PSP.",
        },
        7,
    },
    {
        "Scripts",
        "KiriKiri 2 & XP3 tech",
        {118, 226, 168, 255},
        {
            "XP3 v2 index: zlib-compressed, readable names.",
            "Filter (xp3filter.tjs): XOR with (adlr & 0xFF).",
            "",
            "  data.xp3   ->  307 .ks scripts, 46 .tjs",
            "  patch.xp3  ->  305 .ks scripts, 48 .tft fonts",
            "  plugins    ->  KAGParserEx, wuvorbis, extrans",
            "",
            "Next step: KAG compiler -> compact VM bytecode.",
        },
        8,
    },
    {
        "Stats",
        "PC archive summary",
        {255, 168, 108, 255},
        {
            "Total PC install size: ~1.8 GB across 7 archives.",
            "  voice.xp3        908.9 MB  (17,556 files)",
            "  parts.xp3        315.2 MB  (1,515 files)",
            "  win11fix_yns.xp3 284.3 MB  (2 AVI movies)",
            "  char.xp3         130.5 MB  (1,811 files)",
            "  event.xp3         73.0 MB  (308 files)",
            "  patch.xp3         51.1 MB  (748 files)",
            "  data.xp3           1.6 MB  (354 files)",
        },
        8,
    },
    {
        "Collection",
        "Your own scans & photos",
        {255, 136, 186, 255},
        {
            "Keep your own scans of the box, manual, or disc",
            "inside:",
            "  ms0:/PSP/GAME/LuminousRabbit/collection/",
            "",
            "No game files are ever bundled inside this EBOOT.",
            "Everything stays local on your Memory Stick.",
        },
        6,
    },
};

constexpr int kRoomCount = static_cast<int>(sizeof(kRooms) / sizeof(kRooms[0]));

bool g_running = true;

#ifdef __PSP__
enum PspButton {
    kBtnUp = 1u << 0,
    kBtnDown = 1u << 1,
    kBtnLeft = 1u << 2,
    kBtnRight = 1u << 3,
    kBtnAccept = 1u << 4,
    kBtnBack = 1u << 5,
    kBtnStart = 1u << 6,
    kBtnTriangle = 1u << 7,
    kBtnL = 1u << 8,
    kBtnR = 1u << 9,
};

std::uint32_t read_psp_buttons() {
    SceCtrlData pad{};
    sceCtrlPeekBufferPositive(&pad, 1);
    std::uint32_t mask = 0;
    if (pad.Buttons & PSP_CTRL_UP) mask |= kBtnUp;
    if (pad.Buttons & PSP_CTRL_DOWN) mask |= kBtnDown;
    if (pad.Buttons & PSP_CTRL_LEFT) mask |= kBtnLeft;
    if (pad.Buttons & PSP_CTRL_RIGHT) mask |= kBtnRight;
    if (pad.Buttons & PSP_CTRL_CROSS) mask |= kBtnAccept;
    if (pad.Buttons & PSP_CTRL_CIRCLE) mask |= kBtnBack;
    if (pad.Buttons & PSP_CTRL_START) mask |= kBtnStart;
    if (pad.Buttons & PSP_CTRL_TRIANGLE) mask |= kBtnTriangle;
    if (pad.Buttons & PSP_CTRL_LTRIGGER) mask |= kBtnL;
    if (pad.Buttons & PSP_CTRL_RTRIGGER) mask |= kBtnR;
    return mask;
}
#else
enum PspButton {
    kBtnUp = 1u << 0,
    kBtnDown = 1u << 1,
    kBtnLeft = 1u << 2,
    kBtnRight = 1u << 3,
    kBtnAccept = 1u << 4,
    kBtnBack = 1u << 5,
    kBtnStart = 1u << 6,
    kBtnTriangle = 1u << 7,
    kBtnL = 1u << 8,
    kBtnR = 1u << 9,
};
std::uint32_t read_psp_buttons() { return 0; }
#endif

std::string find_data_dir() {
    static const char *const kCandidates[] = {
        "ms0:/PSP/GAME/LuminousRabbit/data",
        "data",
        "psp_data",
    };
    for (const char *path : kCandidates) {
        std::ifstream test(std::string(path) + "/scripts/order.txt");
        if (test) return path;
    }
    return "data";
}

void set_color(SDL_Renderer *r, Color c) { SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a); }

void fill_rect(SDL_Renderer *r, int x, int y, int w, int h, Color c) {
    SDL_Rect rect{x, y, w, h};
    set_color(r, c);
    SDL_RenderFillRect(r, &rect);
}

void stroke_rect(SDL_Renderer *r, int x, int y, int w, int h, Color c) {
    SDL_Rect rect{x, y, w, h};
    set_color(r, c);
    SDL_RenderDrawRect(r, &rect);
}

void draw_text(SDL_Renderer *r, int x, int y, const char *text, Color c, int scale = 1) {
    set_color(r, c);
    int cx = x;
    for (const char *p = text; *p != '\0'; ++p) {
        const unsigned char ch = static_cast<unsigned char>(*p);
        if (ch == '\n') {
            cx = x;
            y += 10 * scale;
            continue;
        }
        if (ch >= 32 && ch <= 126) {
            const std::uint8_t *glyph = kFont8x8[ch - 32];
            for (int row = 0; row < 8; ++row) {
                const std::uint8_t bits = glyph[row];
                if (!bits) continue;
                for (int col = 0; col < 8; ++col) {
                    if (bits & (0x80u >> col)) {
                        SDL_Rect px{cx + col * scale, y + row * scale, scale, scale};
                        SDL_RenderFillRect(r, &px);
                    }
                }
            }
        }
        cx += 8 * scale;
    }
}

void draw_background(SDL_Renderer *r, const std::vector<Star> &stars, float time, bool animate_stars) {
    // Vertical twilight gradient.
    for (int y = 0; y < kScreenH; y += 2) {
        const float t = static_cast<float>(y) / static_cast<float>(kScreenH);
        const Color c{
            static_cast<std::uint8_t>(kBgTop.r + (kBgBottom.r - kBgTop.r) * t),
            static_cast<std::uint8_t>(kBgTop.g + (kBgBottom.g - kBgTop.g) * t),
            static_cast<std::uint8_t>(kBgTop.b + (kBgBottom.b - kBgTop.b) * t),
            255,
        };
        fill_rect(r, 0, y, kScreenW, 2, c);
    }
    if (!animate_stars) return;
    for (const Star &s : stars) {
        const float pulse = 0.45f + 0.55f * (0.5f + 0.5f * std::sin(time * s.speed + s.phase));
        const std::uint8_t alpha = static_cast<std::uint8_t>(pulse * 220.f);
        fill_rect(r, static_cast<int>(s.x), static_cast<int>(s.y), s.size, s.size, {220, 234, 255, alpha});
    }
}

void draw_button(SDL_Renderer *r, int x, int y, int w, int h, const char *label, bool selected, Color accent) {
    const Color body = selected ? Color{36, 52, 98, 245} : Color{19, 27, 56, 220};
    fill_rect(r, x, y, w, h, body);
    fill_rect(r, x, y, 4, h, selected ? accent : Color{54, 72, 120, 200});
    stroke_rect(r, x, y, w, h, selected ? accent : Color{62, 82, 134, 150});
    draw_text(r, x + 14, y + (h - 8) / 2, label, selected ? kText : kMuted, 1);
}

void draw_room_card(SDL_Renderer *r, int x, int y, int w, int h, const RoomInfo &room, bool selected) {
    fill_rect(r, x, y, w, h, selected ? Color{34, 42, 78, 245} : Color{19, 24, 50, 225});
    fill_rect(r, x, y, w, 4, room.accent);
    stroke_rect(r, x, y, w, h, selected ? room.accent : Color{64, 78, 126, 150});
    draw_text(r, x + 10, y + 14, room.title, kText, 1);
    draw_text(r, x + 10, y + 30, room.subtitle, kMuted, 1);
}

}  // namespace

int main(int, char **) {
#ifdef __PSP__
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    scePowerSetClockFrequency(333, 333, 166);
#endif
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS) != 0) return 1;
    SDL_Window *window = SDL_CreateWindow("Luminous Rabbit", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                          kScreenW, kScreenH, SDL_WINDOW_SHOWN);
    SDL_Renderer *renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (renderer == nullptr) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (window == nullptr || renderer == nullptr) {
        SDL_Quit();
        return 1;
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    lr::VnEngine vn(renderer, find_data_dir());

    SDL_Texture *logo = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, kLogoW, kLogoH);
    if (logo != nullptr) {
        SDL_UpdateTexture(logo, nullptr, kLogoPixels, kLogoW * 4);
        SDL_SetTextureBlendMode(logo, SDL_BLENDMODE_BLEND);
    }

    // Subtle fireflies / stars across the night sky.
    std::vector<Star> stars;
    for (int i = 0; i < 36; ++i) {
        const float fx = static_cast<float>((i * 137 + 29) % (kScreenW - 8));
        const float fy = static_cast<float>((i * 89 + 17) % (kScreenH - 8));
        stars.push_back({fx, fy, static_cast<float>(i) * 0.7f, 0.8f + static_cast<float>(i % 5) * 0.35f,
                         static_cast<std::uint8_t>((i % 4 == 0) ? 2 : 1)});
    }

    Screen screen = Screen::Main;
    int main_sel = 0;
    int museum_sel = 0;
    int setting_sel = 0;
    bool stars_on = true;
    bool clock_333 = true;

    std::uint32_t prev_buttons = 0;
    const std::uint32_t start_ticks = SDL_GetTicks();

    while (g_running) {
        std::uint32_t buttons = read_psp_buttons();
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) g_running = false;
            if (event.type == SDL_KEYDOWN) {
                switch (event.key.keysym.sym) {
                case SDLK_UP: buttons |= kBtnUp; break;
                case SDLK_DOWN: buttons |= kBtnDown; break;
                case SDLK_LEFT: buttons |= kBtnLeft; break;
                case SDLK_RIGHT: buttons |= kBtnRight; break;
                case SDLK_RETURN: case SDLK_z: buttons |= kBtnAccept; break;
                case SDLK_ESCAPE: case SDLK_x: buttons |= kBtnBack; break;
                case SDLK_h: buttons |= kBtnTriangle; break;
                case SDLK_q: buttons |= kBtnL; break;
                case SDLK_e: buttons |= kBtnR; break;
                default: break;
                }
            }
        }
        const std::uint32_t pressed = buttons & ~prev_buttons;
        prev_buttons = buttons;

        if (screen == Screen::Main) {
            if (pressed & kBtnUp) main_sel = (main_sel + 3) % 4;
            if (pressed & kBtnDown) main_sel = (main_sel + 1) % 4;
            if (pressed & kBtnStart) screen = Screen::Museum;
            if (pressed & kBtnAccept) {
                if (main_sel == 0) {
                    if (vn.has_data() && vn.start(true)) screen = Screen::Playing;
                    else screen = Screen::PlayNotice;
                } else if (main_sel == 1) screen = Screen::Museum;
                else if (main_sel == 2) screen = Screen::Settings;
                else g_running = false;
            }
        } else if (screen == Screen::Playing) {
            if (pressed & kBtnAccept) vn.advance();
            if (pressed & kBtnTriangle) vn.toggle_ui();
            if (pressed & kBtnL) vn.step_scenario(-1);
            if (pressed & kBtnR) vn.step_scenario(1);
            if (pressed & kBtnBack) {
                vn.save_progress();
                vn.stop_audio();
                screen = Screen::Main;
            }
        } else if (screen == Screen::Museum) {
            const int col = museum_sel % 2;
            const int row = museum_sel / 2;
            if (pressed & kBtnLeft) museum_sel = row * 2 + (col ^ 1);
            if (pressed & kBtnRight) museum_sel = row * 2 + (col ^ 1);
            if (pressed & kBtnUp) museum_sel = ((row + 2) % 3) * 2 + col;
            if (pressed & kBtnDown) museum_sel = ((row + 1) % 3) * 2 + col;
            if (pressed & kBtnAccept) screen = Screen::Room;
            if (pressed & kBtnBack) screen = Screen::Main;
        } else if (screen == Screen::Room) {
            if (pressed & kBtnBack) screen = Screen::Museum;
            if (pressed & kBtnLeft) museum_sel = (museum_sel + kRoomCount - 1) % kRoomCount;
            if (pressed & kBtnRight) museum_sel = (museum_sel + 1) % kRoomCount;
        } else if (screen == Screen::PlayNotice) {
            if (pressed & (kBtnBack | kBtnAccept)) screen = Screen::Main;
        } else if (screen == Screen::Settings) {
            if (pressed & (kBtnUp | kBtnDown)) setting_sel ^= 1;
            if (pressed & kBtnAccept) {
                if (setting_sel == 0) {
                    clock_333 = !clock_333;
#ifdef __PSP__
                    scePowerSetClockFrequency(clock_333 ? 333 : 222, clock_333 ? 333 : 222, clock_333 ? 166 : 111);
#endif
                } else {
                    stars_on = !stars_on;
                }
            }
            if (pressed & kBtnBack) screen = Screen::Main;
        }

        const float elapsed = static_cast<float>(SDL_GetTicks() - start_ticks) / 1000.f;
        if (screen == Screen::Playing) {
            vn.render(elapsed);
            SDL_RenderPresent(renderer);
            SDL_Delay(16);
            continue;
        }
        draw_background(renderer, stars, elapsed, stars_on);

        if (screen == Screen::Main) {
            // Header
            draw_text(renderer, 22, 18, "Luminous Rabbit", kText, 2);
            draw_text(renderer, 22, 38, "Yosuga no Sora  (PSP Engine v0.2.0)", kMuted, 1);

            // NSFW badge
            fill_rect(renderer, 22, 54, 210, 16, {62, 24, 30, 220});
            stroke_rect(renderer, 22, 54, 210, 16, kWarn);
            draw_text(renderer, 30, 58, "18+ NSFW / SENSITIVE THEMES", kWarn, 1);

            // Menu buttons
            char play_label[64];
            if (vn.has_data())
                std::snprintf(play_label, sizeof play_label, "Play (%zu scene%s)", vn.scenario_count(), vn.scenario_count() == 1 ? "" : "s");
            else
                std::snprintf(play_label, sizeof play_label, "Play (no data yet)");
            draw_button(renderer, 22, 86, 210, 28, play_label, main_sel == 0, kAccent);
            draw_button(renderer, 22, 122, 210, 28, "Digital Museum", main_sel == 1, kLavender);
            draw_button(renderer, 22, 158, 210, 28, "Settings", main_sel == 2, kGold);
            draw_button(renderer, 22, 194, 210, 28, "Exit", main_sel == 3, kWarn);

            // Provisional logo card on the right
            fill_rect(renderer, 300, 54, 154, 154, {13, 19, 36, 235});
            stroke_rect(renderer, 300, 54, 154, 154, {92, 122, 184, 180});
            if (logo != nullptr) {
                SDL_Rect dst{317, 71, 120, 120};
                SDL_RenderCopy(renderer, logo, nullptr, &dst);
            }
            draw_text(renderer, 314, 214, "provisional logo", kMuted, 1);

            // Footer
            fill_rect(renderer, 0, kScreenH - 22, kScreenW, 22, {8, 12, 28, 210});
            draw_text(renderer, 16, kScreenH - 15, "D-Pad: Move   X: Open   START: Museum", kMuted, 1);
            draw_text(renderer, 424, kScreenH - 15, kVersion, kAccent, 1);
        } else if (screen == Screen::Museum) {
            draw_text(renderer, 22, 16, "Digital Museum", kText, 2);
            draw_text(renderer, 22, 36, "No game files bundled - local PC data only", kMuted, 1);

            for (int i = 0; i < kRoomCount; ++i) {
                const int col = i % 2;
                const int row = i / 2;
                draw_room_card(renderer, 22 + col * 224, 58 + row * 60, 212, 50, kRooms[i], i == museum_sel);
            }

            fill_rect(renderer, 0, kScreenH - 22, kScreenW, 22, {8, 12, 28, 210});
            draw_text(renderer, 16, kScreenH - 15, "D-Pad: Select   X: Enter   O: Back", kMuted, 1);
        } else if (screen == Screen::Room) {
            const RoomInfo &room = kRooms[museum_sel];
            fill_rect(renderer, 0, 0, kScreenW, 4, room.accent);
            draw_text(renderer, 22, 18, room.title, kText, 2);
            draw_text(renderer, 22, 38, room.subtitle, room.accent, 1);

            fill_rect(renderer, 22, 58, 436, 178, {16, 22, 46, 232});
            stroke_rect(renderer, 22, 58, 436, 178, room.accent);
            for (int i = 0; i < room.line_count; ++i) {
                draw_text(renderer, 36, 76 + i * 18, room.body[i], kText, 1);
            }

            fill_rect(renderer, 0, kScreenH - 22, kScreenW, 22, {8, 12, 28, 210});
            draw_text(renderer, 16, kScreenH - 15, "L/R: Switch room   O: Back to Museum", kMuted, 1);
        } else if (screen == Screen::PlayNotice) {
            draw_text(renderer, 22, 18, "VN Engine Status", kText, 2);
            fill_rect(renderer, 22, 58, 436, 164, {16, 22, 46, 235});
            stroke_rect(renderer, 22, 58, 436, 164, kAccent);
            draw_text(renderer, 36, 76, "No converted game data found in:", kMuted, 1);
            draw_text(renderer, 36, 94, "  ms0:/PSP/GAME/LuminousRabbit/data/", kGold, 1);
            draw_text(renderer, 36, 122, "Next milestones:", kAccent, 1);
            draw_text(renderer, 36, 140, "  1. Convert XP3 -> PNG/OGG/bytecode", kText, 1);
            draw_text(renderer, 36, 158, "  2. KAG script VM + text box", kText, 1);
            draw_text(renderer, 36, 176, "  3. BG/sprite layers + audio playback", kText, 1);
            fill_rect(renderer, 0, kScreenH - 22, kScreenW, 22, {8, 12, 28, 210});
            draw_text(renderer, 16, kScreenH - 15, "X / O: Back", kMuted, 1);
        } else if (screen == Screen::Settings) {
            draw_text(renderer, 22, 18, "Settings", kText, 2);
            draw_button(renderer, 22, 76, 320, 32, clock_333 ? "CPU Clock: 333 MHz (Fast)" : "CPU Clock: 222 MHz (Stock)",
                        setting_sel == 0, kAccent);
            draw_button(renderer, 22, 120, 320, 32, stars_on ? "Background stars: ON" : "Background stars: OFF",
                        setting_sel == 1, kLavender);
            draw_text(renderer, 22, 176, "Zero copyrighted assets are stored in git.", kMuted, 1);
            draw_text(renderer, 22, 194, "Provisional logo can be swapped anytime.", kMuted, 1);
            fill_rect(renderer, 0, kScreenH - 22, kScreenW, 22, {8, 12, 28, 210});
            draw_text(renderer, 16, kScreenH - 15, "D-Pad: Select   X: Toggle   O: Back", kMuted, 1);
        }

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    if (logo != nullptr) SDL_DestroyTexture(logo);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
#ifdef __PSP__
    sceKernelExitGame();
#endif
    return 0;
}
