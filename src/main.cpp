// Luminous Rabbit — PSP Launcher, VN Runtime & Live Digital Museum (480x272)
// For Yosuga no Sora (PC, KiriKiri 2). Contains NO game assets.

#include "font8x8.h"
#include "logo_data.h"
#include "museum.hpp"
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
constexpr const char *kVersion = "0.3.0";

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
constexpr Color kMint{118, 226, 168, 255};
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
        "Live Ogg Vorbis player",
        {196, 152, 255, 255},
        {},
        0,
    },
    {
        "Gallery",
        "Local BG/CG & sprite viewer",
        {255, 224, 130, 255},
        {},
        0,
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
        },
        6,
    },
    {
        "Stats",
        "Memory Stick & PC summary",
        {255, 168, 108, 255},
        {},
        0,
    },
    {
        "Collection",
        "Your own scans & photos",
        {255, 136, 186, 255},
        {},
        0,
    },
};

constexpr int kRoomCount = static_cast<int>(sizeof(kRooms) / sizeof(kRooms[0]));
constexpr int kRoomHistory = 0;
constexpr int kRoomMusic = 1;
constexpr int kRoomGallery = 2;
constexpr int kRoomScripts = 3;
constexpr int kRoomStats = 4;
constexpr int kRoomCollection = 5;

bool g_running = true;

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
    kBtnSquare = 1u << 10,
};

#ifdef __PSP__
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
    if (pad.Buttons & PSP_CTRL_SQUARE) mask |= kBtnSquare;
    if (pad.Buttons & PSP_CTRL_LTRIGGER) mask |= kBtnL;
    if (pad.Buttons & PSP_CTRL_RTRIGGER) mask |= kBtnR;
    return mask;
}
#else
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

std::string find_collection_dir(const std::string &data_dir) {
    if (data_dir.size() >= 5 && data_dir.substr(data_dir.size() - 5) == "/data") {
        return data_dir.substr(0, data_dir.size() - 5) + "/collection";
    }
    return "collection";
}

std::string truncate_str(const std::string &s, std::size_t max_len) {
    if (s.size() <= max_len) return s;
    if (max_len <= 2) return s.substr(0, max_len);
    return s.substr(0, max_len - 2) + "..";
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

void draw_fit_texture(SDL_Renderer *r, SDL_Texture *tex, int tw, int th, int bx, int by, int bw, int bh) {
    if (tex == nullptr || tw <= 0 || th <= 0 || bw <= 0 || bh <= 0) return;
    const float scale = std::min(static_cast<float>(bw) / static_cast<float>(tw),
                                 static_cast<float>(bh) / static_cast<float>(th));
    const int dw = std::max(1, static_cast<int>(tw * scale));
    const int dh = std::max(1, static_cast<int>(th * scale));
    SDL_Rect dst{bx + (bw - dw) / 2, by + (bh - dh) / 2, dw, dh};
    SDL_RenderCopy(r, tex, nullptr, &dst);
}

void draw_scrollbar(SDL_Renderer *r, int x, int y, int h, int count, int scroll, int visible) {
    if (count <= visible) return;
    fill_rect(r, x, y, 3, h, {38, 48, 86, 200});
    const int thumb_h = std::max(10, h * visible / count);
    const int max_scroll = count - visible;
    const int thumb_y = y + (h - thumb_h) * scroll / max_scroll;
    fill_rect(r, x, thumb_y, 3, thumb_h, kAccent);
}

void render_music_room(SDL_Renderer *r, lr::Museum &museum, const lr::VnEngine &vn, Color accent) {
    const auto &items = museum.audio();
    fill_rect(r, 22, 56, 436, 182, {16, 22, 46, 232});
    stroke_rect(r, 22, 56, 436, 182, accent);

    if (items.empty()) {
        draw_text(r, 36, 92, "No local .ogg audio found in:", kMuted, 1);
        draw_text(r, 36, 112, "  data/bgm/  or  data/se/", kGold, 1);
        draw_text(r, 36, 140, "Run tools/build_psp_data.py to convert", kText, 1);
        draw_text(r, 36, 158, "BGM and SFX from your own PC copy.", kText, 1);
        return;
    }

    constexpr int kRows = 7;
    lr::clamp_scroll(museum.audio_sel, museum.audio_scroll, static_cast<int>(items.size()), kRows);

    // Top status bar inside panel
    char hdr[64];
    std::snprintf(hdr, sizeof hdr, "BGM: %zu   SE: %zu   (%d/%zu)", museum.bgm_count(), museum.se_count(),
                  museum.audio_sel + 1, items.size());
    draw_text(r, 34, 66, hdr, kMuted, 1);

    const std::string playing = vn.is_audio_playing() ? vn.playing_label() : std::string();
    const char *now_ptr = playing.empty() ? "stopped" : playing.c_str();
    char now_buf[64];
    std::snprintf(now_buf, sizeof now_buf, "Now: %s", truncate_str(now_ptr, 20).c_str());
    draw_text(r, 260, 66, now_buf, playing.empty() ? kMuted : kMint, 1);
    fill_rect(r, 30, 80, 420, 1, {62, 78, 126, 160});

    for (int row = 0; row < kRows; ++row) {
        const int idx = museum.audio_scroll + row;
        if (idx >= static_cast<int>(items.size())) break;
        const auto &item = items[static_cast<std::size_t>(idx)];
        const bool sel = (idx == museum.audio_sel);
        const bool active = (!playing.empty() && playing == item.name);
        const int ry = 88 + row * 20;
        if (sel) fill_rect(r, 30, ry - 2, 412, 16, {44, 56, 102, 235});
        const char *tag = item.is_se ? "[SE ]" : "[BGM]";
        draw_text(r, 36, ry + 2, tag, item.is_se ? kGold : kLavender, 1);
        draw_text(r, 84, ry + 2, truncate_str(item.name, 34).c_str(), sel ? kText : kMuted, 1);
        if (active) draw_text(r, 384, ry + 2, "PLAYING", kMint, 1);
    }
    draw_scrollbar(r, 448, 88, kRows * 20 - 4, static_cast<int>(items.size()), museum.audio_scroll, kRows);
}

void render_image_room(SDL_Renderer *r, lr::Museum &museum, const std::vector<lr::MuseumEntry> &items,
                       int &sel, int &scroll, const char *mode_label, const char *empty_line1,
                       const char *empty_line2, Color accent) {
    fill_rect(r, 22, 56, 436, 182, {16, 22, 46, 232});
    stroke_rect(r, 22, 56, 436, 182, accent);

    if (items.empty()) {
        draw_text(r, 36, 94, empty_line1, kMuted, 1);
        draw_text(r, 36, 114, empty_line2, kGold, 1);
        draw_text(r, 36, 144, "No game images are ever bundled in git.", kText, 1);
        return;
    }

    constexpr int kRows = 7;
    lr::clamp_scroll(sel, scroll, static_cast<int>(items.size()), kRows);

    char hdr[64];
    std::snprintf(hdr, sizeof hdr, "%s  (%d/%zu)", mode_label, sel + 1, items.size());
    draw_text(r, 32, 65, hdr, accent, 1);
    fill_rect(r, 30, 79, 156, 1, {62, 78, 126, 160});

    for (int row = 0; row < kRows; ++row) {
        const int idx = scroll + row;
        if (idx >= static_cast<int>(items.size())) break;
        const bool is_sel = (idx == sel);
        const int ry = 87 + row * 20;
        if (is_sel) fill_rect(r, 30, ry - 2, 150, 16, {44, 56, 102, 235});
        draw_text(r, 36, ry + 2, truncate_str(items[static_cast<std::size_t>(idx)].name, 17).c_str(),
                  is_sel ? kText : kMuted, 1);
    }
    draw_scrollbar(r, 183, 87, kRows * 20 - 4, static_cast<int>(items.size()), scroll, kRows);

    // Right preview pane
    constexpr int px = 196, py = 66, pw = 252, ph = 148;
    fill_rect(r, px, py, pw, ph, {8, 10, 22, 240});
    stroke_rect(r, px, py, pw, ph, {70, 86, 134, 180});

    const auto &cur = items[static_cast<std::size_t>(sel)];
    int tw = 0, th = 0;
    SDL_Texture *tex = museum.get_preview(cur.path, tw, th);
    if (tex != nullptr) {
        draw_fit_texture(r, tex, tw, th, px + 2, py + 2, pw - 4, ph - 4);
        char meta[64];
        std::snprintf(meta, sizeof meta, "%s  %dx%d", truncate_str(cur.name, 18).c_str(), tw, th);
        draw_text(r, px, py + ph + 6, meta, kMuted, 1);
    } else {
        draw_text(r, px + 56, py + 68, "Unable to load PNG", kWarn, 1);
    }
}

void render_fullscreen_preview(SDL_Renderer *r, lr::Museum &museum, const std::vector<lr::MuseumEntry> &items, int sel) {
    fill_rect(r, 0, 0, kScreenW, kScreenH, {0, 0, 0, 255});
    if (items.empty()) return;
    const auto &cur = items[static_cast<std::size_t>(sel)];
    int tw = 0, th = 0;
    SDL_Texture *tex = museum.get_preview(cur.path, tw, th);
    if (tex != nullptr) {
        draw_fit_texture(r, tex, tw, th, 0, 0, kScreenW, kScreenH);
    }
    fill_rect(r, 0, kScreenH - 18, kScreenW, 18, {6, 10, 22, 200});
    char bar[96];
    std::snprintf(bar, sizeof bar, "%s (%d/%zu)  D-Pad: Browse  X/O: Close", truncate_str(cur.name, 16).c_str(),
                  sel + 1, items.size());
    draw_text(r, 10, kScreenH - 13, bar, kText, 1);
}

void render_stats_room(SDL_Renderer *r, const lr::Museum &museum, const lr::VnEngine &vn, Color accent) {
    fill_rect(r, 22, 56, 436, 182, {16, 22, 46, 232});
    stroke_rect(r, 22, 56, 436, 182, accent);

    draw_text(r, 34, 68, "Memory Stick (local converted data)", kAccent, 1);
    char line[80];
    std::snprintf(line, sizeof line, "  Scripts (.lrvn): %zu", museum.script_count());
    draw_text(r, 34, 86, line, kText, 1);
    std::snprintf(line, sizeof line, "  BG / CG (.png):  %zu", museum.bg_images().size());
    draw_text(r, 34, 102, line, kText, 1);
    std::snprintf(line, sizeof line, "  Sprites (.png):  %zu", museum.char_images().size());
    draw_text(r, 34, 118, line, kText, 1);
    std::snprintf(line, sizeof line, "  BGM / SE (.ogg): %zu / %zu", museum.bgm_count(), museum.se_count());
    draw_text(r, 34, 134, line, kText, 1);
    std::snprintf(line, sizeof line, "  Collection art:  %zu", museum.collection().size());
    draw_text(r, 34, 150, line, kText, 1);

    lr::SaveState saved;
    if (vn.load_progress(saved)) {
        std::snprintf(line, sizeof line, "  Save file:       %s (op %zu)", truncate_str(saved.scenario, 16).c_str(),
                      saved.pc);
        draw_text(r, 34, 166, line, kMint, 1);
    } else {
        draw_text(r, 34, 166, "  Save file:       none yet", kMuted, 1);
    }

    fill_rect(r, 34, 186, 412, 1, {62, 78, 126, 160});
    draw_text(r, 34, 196, "PC source: ~1.8 GB across 7 .xp3 archives", kMuted, 1);
    draw_text(r, 34, 212, "  voice: 908M  parts: 315M  char: 130M  event: 73M", kMuted, 1);
}

void render_scripts_room(SDL_Renderer *r, const RoomInfo &room, const lr::Museum &museum) {
    fill_rect(r, 22, 56, 436, 182, {16, 22, 46, 232});
    stroke_rect(r, 22, 56, 436, 182, room.accent);
    for (int i = 0; i < room.line_count; ++i) {
        draw_text(r, 36, 72 + i * 18, room.body[i], kText, 1);
    }
    fill_rect(r, 34, 184, 412, 1, {62, 78, 126, 160});
    char line[80];
    std::snprintf(line, sizeof line, "Compiled LRVN v1 scripts ready: %zu", museum.script_count());
    draw_text(r, 36, 198, line, museum.script_count() > 0 ? kMint : kGold, 1);
    draw_text(r, 36, 214, "Press Play on Home to resume from save.dat.", kMuted, 1);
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

    const std::string data_dir = find_data_dir();
    const std::string collection_dir = find_collection_dir(data_dir);
    lr::VnEngine vn(renderer, data_dir);
    lr::Museum museum(renderer, data_dir, collection_dir);

    SDL_Texture *logo = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, kLogoW, kLogoH);
    if (logo != nullptr) {
        SDL_UpdateTexture(logo, nullptr, kLogoPixels, kLogoW * 4);
        SDL_SetTextureBlendMode(logo, SDL_BLENDMODE_BLEND);
    }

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
                case SDLK_s: buttons |= kBtnSquare; break;
                case SDLK_q: buttons |= kBtnL; break;
                case SDLK_e: buttons |= kBtnR; break;
                case SDLK_SPACE: buttons |= kBtnStart; break;
                default: break;
                }
            }
        }
        const std::uint32_t pressed = buttons & ~prev_buttons;
        prev_buttons = buttons;

        if (screen == Screen::Main) {
            if (pressed & kBtnUp) main_sel = (main_sel + 3) % 4;
            if (pressed & kBtnDown) main_sel = (main_sel + 1) % 4;
            if (pressed & kBtnStart) {
                museum.refresh();
                screen = Screen::Museum;
            }
            if (pressed & kBtnAccept) {
                if (main_sel == 0) {
                    vn.stop_audio();
                    if (vn.has_data() && vn.start(true)) screen = Screen::Playing;
                    else screen = Screen::PlayNotice;
                } else if (main_sel == 1) {
                    museum.refresh();
                    screen = Screen::Museum;
                } else if (main_sel == 2) {
                    screen = Screen::Settings;
                } else {
                    g_running = false;
                }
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
            if (pressed & (kBtnLeft | kBtnRight)) museum_sel = row * 2 + (col ^ 1);
            if (pressed & kBtnUp) museum_sel = ((row + 2) % 3) * 2 + col;
            if (pressed & kBtnDown) museum_sel = ((row + 1) % 3) * 2 + col;
            if (pressed & kBtnAccept) {
                museum.fullscreen_ = false;
                museum.refresh();
                screen = Screen::Room;
            }
            if (pressed & kBtnBack) {
                vn.stop_audio();
                screen = Screen::Main;
            }
        } else if (screen == Screen::Room) {
            auto switch_room = [&](int delta) {
                museum.fullscreen_ = false;
                museum_sel = (museum_sel + delta + kRoomCount) % kRoomCount;
                if (museum_sel != kRoomMusic) vn.stop_audio();
            };

            if (museum.fullscreen_ && (museum_sel == kRoomGallery || museum_sel == kRoomCollection)) {
                const auto &items = (museum_sel == kRoomGallery) ? museum.active_gallery() : museum.collection();
                int &sel = (museum_sel == kRoomGallery) ? museum.gallery_sel : museum.collection_sel;
                if (!items.empty()) {
                    const int n = static_cast<int>(items.size());
                    if (pressed & (kBtnLeft | kBtnUp)) sel = (sel + n - 1) % n;
                    if (pressed & (kBtnRight | kBtnDown)) sel = (sel + 1) % n;
                }
                if (pressed & (kBtnAccept | kBtnBack)) museum.fullscreen_ = false;
            } else {
                if (pressed & kBtnBack) {
                    if (museum_sel == kRoomMusic) vn.stop_audio();
                    screen = Screen::Museum;
                } else if (pressed & kBtnL) {
                    switch_room(-1);
                } else if (pressed & kBtnR) {
                    switch_room(1);
                } else if (museum_sel == kRoomMusic) {
                    const auto &items = museum.audio();
                    const int n = static_cast<int>(items.size());
                    if (n > 0) {
                        if (pressed & kBtnUp) museum.audio_sel = (museum.audio_sel + n - 1) % n;
                        if (pressed & kBtnDown) museum.audio_sel = (museum.audio_sel + 1) % n;
                        if (pressed & kBtnLeft) museum.audio_sel = std::max(0, museum.audio_sel - 7);
                        if (pressed & kBtnRight) museum.audio_sel = std::min(n - 1, museum.audio_sel + 7);
                        if (pressed & kBtnAccept) {
                            const auto &entry = items[static_cast<std::size_t>(museum.audio_sel)];
                            if (vn.is_audio_playing() && vn.playing_label() == entry.name) {
                                vn.stop_audio();
                            } else if (entry.is_se) {
                                vn.play_file_se(entry.path, entry.name);
                            } else {
                                vn.play_file_bgm(entry.path, entry.name);
                            }
                        }
                    }
                    if (pressed & kBtnSquare) vn.stop_audio();
                } else if (museum_sel == kRoomGallery || museum_sel == kRoomCollection) {
                    if (museum_sel == kRoomGallery && (pressed & kBtnSquare)) {
                        museum.gallery_chars_ = !museum.gallery_chars_;
                        museum.gallery_sel = 0;
                        museum.gallery_scroll = 0;
                    }
                    const auto &items = (museum_sel == kRoomGallery) ? museum.active_gallery() : museum.collection();
                    int &sel = (museum_sel == kRoomGallery) ? museum.gallery_sel : museum.collection_sel;
                    const int n = static_cast<int>(items.size());
                    if (n > 0) {
                        if (pressed & kBtnUp) sel = (sel + n - 1) % n;
                        if (pressed & kBtnDown) sel = (sel + 1) % n;
                        if (pressed & kBtnLeft) sel = std::max(0, sel - 7);
                        if (pressed & kBtnRight) sel = std::min(n - 1, sel + 7);
                        if (pressed & kBtnAccept) museum.fullscreen_ = true;
                    }
                } else {
                    if (pressed & kBtnLeft) switch_room(-1);
                    if (pressed & kBtnRight) switch_room(1);
                }
            }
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

        if (screen == Screen::Room && museum.fullscreen_ &&
            (museum_sel == kRoomGallery || museum_sel == kRoomCollection)) {
            const auto &items = (museum_sel == kRoomGallery) ? museum.active_gallery() : museum.collection();
            const int sel = (museum_sel == kRoomGallery) ? museum.gallery_sel : museum.collection_sel;
            render_fullscreen_preview(renderer, museum, items, sel);
            SDL_RenderPresent(renderer);
            SDL_Delay(16);
            continue;
        }

        draw_background(renderer, stars, elapsed, stars_on);

        if (screen == Screen::Main) {
            draw_text(renderer, 22, 18, "Luminous Rabbit", kText, 2);
            draw_text(renderer, 22, 38, "Yosuga no Sora  (PSP Engine v0.3.0)", kMuted, 1);

            fill_rect(renderer, 22, 54, 210, 16, {62, 24, 30, 220});
            stroke_rect(renderer, 22, 54, 210, 16, kWarn);
            draw_text(renderer, 30, 58, "18+ NSFW / SENSITIVE THEMES", kWarn, 1);

            char play_label[64];
            if (vn.has_data())
                std::snprintf(play_label, sizeof play_label, "Play (%zu scene%s)", vn.scenario_count(),
                              vn.scenario_count() == 1 ? "" : "s");
            else
                std::snprintf(play_label, sizeof play_label, "Play (no data yet)");
            draw_button(renderer, 22, 86, 210, 28, play_label, main_sel == 0, kAccent);
            draw_button(renderer, 22, 122, 210, 28, "Digital Museum", main_sel == 1, kLavender);
            draw_button(renderer, 22, 158, 210, 28, "Settings", main_sel == 2, kGold);
            draw_button(renderer, 22, 194, 210, 28, "Exit", main_sel == 3, kWarn);

            fill_rect(renderer, 300, 54, 154, 154, {13, 19, 36, 235});
            stroke_rect(renderer, 300, 54, 154, 154, {92, 122, 184, 180});
            if (logo != nullptr) {
                SDL_Rect dst{317, 71, 120, 120};
                SDL_RenderCopy(renderer, logo, nullptr, &dst);
            }
            draw_text(renderer, 314, 214, "provisional logo", kMuted, 1);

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
            draw_text(renderer, 22, 16, room.title, kText, 2);
            draw_text(renderer, 22, 36, room.subtitle, room.accent, 1);

            const char *footer = "L/R: Switch room   O: Back to Museum";
            if (museum_sel == kRoomHistory) {
                fill_rect(renderer, 22, 56, 436, 182, {16, 22, 46, 232});
                stroke_rect(renderer, 22, 56, 436, 182, room.accent);
                for (int i = 0; i < room.line_count; ++i) {
                    draw_text(renderer, 36, 72 + i * 19, room.body[i], kText, 1);
                }
            } else if (museum_sel == kRoomMusic) {
                render_music_room(renderer, museum, vn, room.accent);
                footer = "Up/Dn: Track  X: Play  []: Stop  L/R: Room  O: Back";
            } else if (museum_sel == kRoomGallery) {
                render_image_room(renderer, museum, museum.active_gallery(), museum.gallery_sel, museum.gallery_scroll,
                                  museum.gallery_chars_ ? "Sprites" : "BG / CG",
                                  "No converted images found in:", "  data/bg/  or  data/char/", room.accent);
                footer = "X: Full  []: BG/Char  L/R: Room  O: Back";
            } else if (museum_sel == kRoomScripts) {
                render_scripts_room(renderer, room, museum);
            } else if (museum_sel == kRoomStats) {
                render_stats_room(renderer, museum, vn, room.accent);
            } else if (museum_sel == kRoomCollection) {
                render_image_room(renderer, museum, museum.collection(), museum.collection_sel,
                                  museum.collection_scroll, "Collection", "Put your own box/manual/disc scans in:",
                                  "  ms0:/PSP/GAME/LuminousRabbit/collection/", room.accent);
                footer = "Up/Dn: Select  X: Full  L/R: Room  O: Back";
            }

            fill_rect(renderer, 0, kScreenH - 22, kScreenW, 22, {8, 12, 28, 210});
            draw_text(renderer, 14, kScreenH - 15, footer, kMuted, 1);
        } else if (screen == Screen::PlayNotice) {
            draw_text(renderer, 22, 18, "VN Engine Status", kText, 2);
            fill_rect(renderer, 22, 58, 436, 164, {16, 22, 46, 235});
            stroke_rect(renderer, 22, 58, 436, 164, kAccent);
            draw_text(renderer, 36, 76, "No converted game data found in:", kMuted, 1);
            draw_text(renderer, 36, 94, "  ms0:/PSP/GAME/LuminousRabbit/data/", kGold, 1);
            draw_text(renderer, 36, 122, "How to generate your local data:", kAccent, 1);
            draw_text(renderer, 36, 140, "  1. Run tools/kag_compile.py on your PC copy", kText, 1);
            draw_text(renderer, 36, 158, "  2. Run tools/build_psp_data.py -> data/", kText, 1);
            draw_text(renderer, 36, 176, "  3. Copy data/ beside EBOOT.PBP on PSP", kText, 1);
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

    museum.destroy_preview();
    if (logo != nullptr) SDL_DestroyTexture(logo);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
#ifdef __PSP__
    sceKernelExitGame();
#endif
    return 0;
}
