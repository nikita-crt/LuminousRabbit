// Luminous Rabbit — PSP Launcher, VN Runtime & Live Digital Museum (480x272)
// For Yosuga no Sora (PC, KiriKiri 2). Contains NO game assets.

#include "font8x8.h"
#include "logo_data.h"
#include "museum.hpp"
#include "music_player.hpp"
#include "theme.hpp"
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
constexpr const char *kVersion = "0.4.0";

using Color = lr::UiColor;
const lr::UiTheme *g_theme = &lr::get_theme(lr::ThemeId::NightRabbit);

enum class Screen { Main, Playing, Museum, Room, PlayNotice, Settings };

struct RoomInfo {
    const char *title;
    const char *subtitle;
    int accent_slot;  // 0=accent, 1=lavender, 2=gold, 3=mint, 4=orange/accent, 5=pink/lavender
    const char *body[8];
    int line_count;
};

static const RoomInfo kRooms[] = {
    {
        "History",
        "Origin & PSP port notes",
        0,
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
        "2000s piano player",
        1,
        {},
        0,
    },
    {
        "Gallery",
        "BG/CG & sprite viewer",
        2,
        {},
        0,
    },
    {
        "Scripts",
        "KiriKiri 2 & XP3 tech",
        3,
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
        "Local & PC summary",
        4,
        {},
        0,
    },
    {
        "Collection",
        "Your own scans & photos",
        5,
        {},
        0,
    },
};

Color room_accent(int slot) {
    const auto &t = *g_theme;
    switch (slot) {
    case 0: return t.accent;
    case 1: return t.lavender;
    case 2: return t.gold;
    case 3: return t.mint;
    case 4: return t.light_ui ? Color{216, 118, 42, 255} : Color{255, 168, 108, 255};
    case 5: return t.light_ui ? Color{206, 86, 146, 255} : Color{255, 136, 186, 255};
    default: return t.accent;
    }
}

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

void draw_title(SDL_Renderer *r, int x, int y, const char *text, int scale = 2) {
    if (g_theme->title_shadow.a > 0) draw_text(r, x + 1, y + 1, text, g_theme->title_shadow, scale);
    draw_text(r, x, y, text, g_theme->title_text, scale);
}

void draw_subtitle(SDL_Renderer *r, int x, int y, const char *text, Color c) {
    if (g_theme->light_ui) draw_text(r, x + 1, y + 1, text, {22, 48, 108, 170}, 1);
    draw_text(r, x, y, text, c, 1);
}

void draw_button(SDL_Renderer *r, int x, int y, int w, int h, const char *label, bool selected, Color accent) {
    const auto &t = *g_theme;
    const Color body = selected ? t.btn_sel_bg : t.btn_bg;
    const Color label_c = selected ? (t.light_ui ? Color{255, 255, 255, 255} : t.text) : t.muted;
    fill_rect(r, x, y, w, h, body);
    fill_rect(r, x, y, 4, h, selected ? (t.light_ui ? Color{255, 255, 255, 255} : accent) : t.btn_stripe_idle);
    stroke_rect(r, x, y, w, h, selected ? accent : t.btn_border_idle);
    draw_text(r, x + 14, y + (h - 8) / 2, label, label_c, 1);
}

void draw_room_card(SDL_Renderer *r, int x, int y, int w, int h, const RoomInfo &room, bool selected) {
    const auto &t = *g_theme;
    const Color accent = room_accent(room.accent_slot);
    const Color body = selected ? (t.light_ui ? Color{255, 255, 255, 248} : Color{34, 42, 78, 245}) : t.panel_bg;
    fill_rect(r, x, y, w, h, body);
    fill_rect(r, x, y, w, 4, accent);
    stroke_rect(r, x, y, w, h, selected ? accent : t.btn_border_idle);
    draw_text(r, x + 10, y + 14, room.title, t.text, 1);
    draw_text(r, x + 10, y + 30, room.subtitle, t.muted, 1);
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
    fill_rect(r, x, y, 3, h, g_theme->divider);
    const int thumb_h = std::max(10, h * visible / count);
    const int max_scroll = count - visible;
    const int thumb_y = y + (h - thumb_h) * scroll / max_scroll;
    fill_rect(r, x, thumb_y, 3, thumb_h, g_theme->accent);
}

void draw_footer(SDL_Renderer *r, int x, const char *text, const char *ver = nullptr) {
    fill_rect(r, 0, kScreenH - 22, kScreenW, 22, g_theme->footer_bg);
    draw_text(r, x, kScreenH - 15, text, g_theme->footer_text, 1);
    if (ver != nullptr) draw_text(r, 424, kScreenH - 15, ver, g_theme->footer_ver, 1);
}

void render_image_room(SDL_Renderer *r, lr::Museum &museum, const std::vector<lr::MuseumEntry> &items,
                       int &sel, int &scroll, const char *mode_label, const char *empty_line1,
                       const char *empty_line2, Color accent) {
    const auto &t = *g_theme;
    fill_rect(r, 22, 56, 436, 182, t.panel_bg);
    stroke_rect(r, 22, 56, 436, 182, accent);

    if (items.empty()) {
        draw_text(r, 36, 94, empty_line1, t.muted, 1);
        draw_text(r, 36, 114, empty_line2, t.gold, 1);
        draw_text(r, 36, 144, "No game images are ever bundled in git.", t.text, 1);
        return;
    }

    constexpr int kRows = 7;
    lr::clamp_scroll(sel, scroll, static_cast<int>(items.size()), kRows);

    char hdr[64];
    std::snprintf(hdr, sizeof hdr, "%s  (%d/%zu)", mode_label, sel + 1, items.size());
    draw_text(r, 32, 65, hdr, accent, 1);
    fill_rect(r, 30, 79, 156, 1, t.divider);

    for (int row = 0; row < kRows; ++row) {
        const int idx = scroll + row;
        if (idx >= static_cast<int>(items.size())) break;
        const bool is_sel = (idx == sel);
        const int ry = 87 + row * 20;
        if (is_sel) fill_rect(r, 30, ry - 2, 150, 16, t.list_sel_bg);
        draw_text(r, 36, ry + 2, truncate_str(items[static_cast<std::size_t>(idx)].name, 17).c_str(),
                  is_sel ? t.text : t.muted, 1);
    }
    draw_scrollbar(r, 183, 87, kRows * 20 - 4, static_cast<int>(items.size()), scroll, kRows);

    constexpr int px = 196, py = 66, pw = 252, ph = 148;
    fill_rect(r, px, py, pw, ph, t.preview_bg);
    stroke_rect(r, px, py, pw, ph, t.btn_border_idle);

    const auto &cur = items[static_cast<std::size_t>(sel)];
    int tw = 0, th = 0;
    SDL_Texture *tex = museum.get_preview(cur.path, tw, th);
    if (tex != nullptr) {
        draw_fit_texture(r, tex, tw, th, px + 2, py + 2, pw - 4, ph - 4);
        char meta[64];
        std::snprintf(meta, sizeof meta, "%s  %dx%d", truncate_str(cur.name, 18).c_str(), tw, th);
        draw_text(r, px, py + ph + 6, meta, t.muted, 1);
    } else {
        draw_text(r, px + 56, py + 68, "Unable to load PNG", t.warn, 1);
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
    draw_text(r, 10, kScreenH - 13, bar, {242, 245, 255, 255}, 1);
}

void render_stats_room(SDL_Renderer *r, const lr::Museum &museum, const lr::VnEngine &vn, Color accent) {
    const auto &t = *g_theme;
    fill_rect(r, 22, 56, 436, 182, t.panel_bg);
    stroke_rect(r, 22, 56, 436, 182, accent);

    draw_text(r, 34, 68, "Memory Stick (local converted data)", t.accent, 1);
    char line[80];
    std::snprintf(line, sizeof line, "  Scripts (.lrvn): %zu", museum.script_count());
    draw_text(r, 34, 86, line, t.text, 1);
    std::snprintf(line, sizeof line, "  BG / CG (.png):  %zu", museum.bg_images().size());
    draw_text(r, 34, 102, line, t.text, 1);
    std::snprintf(line, sizeof line, "  Sprites (.png):  %zu", museum.char_images().size());
    draw_text(r, 34, 118, line, t.text, 1);
    std::snprintf(line, sizeof line, "  BGM / SE (.ogg): %zu / %zu", museum.bgm_count(), museum.se_count());
    draw_text(r, 34, 134, line, t.text, 1);
    std::snprintf(line, sizeof line, "  Collection art:  %zu", museum.collection().size());
    draw_text(r, 34, 150, line, t.text, 1);

    lr::SaveState saved;
    if (vn.load_progress(saved)) {
        std::snprintf(line, sizeof line, "  Save file:       %s (op %zu)", truncate_str(saved.scenario, 16).c_str(),
                      saved.pc);
        draw_text(r, 34, 166, line, t.mint, 1);
    } else {
        draw_text(r, 34, 166, "  Save file:       none yet", t.muted, 1);
    }

    fill_rect(r, 34, 186, 412, 1, t.divider);
    draw_text(r, 34, 196, "PC source: ~1.8 GB across 7 .xp3 archives", t.muted, 1);
    draw_text(r, 34, 212, "  voice: 908M  parts: 315M  char: 130M  event: 73M", t.muted, 1);
}

void render_scripts_room(SDL_Renderer *r, const RoomInfo &room, const lr::Museum &museum) {
    const auto &t = *g_theme;
    const Color accent = room_accent(room.accent_slot);
    fill_rect(r, 22, 56, 436, 182, t.panel_bg);
    stroke_rect(r, 22, 56, 436, 182, accent);
    for (int i = 0; i < room.line_count; ++i) {
        draw_text(r, 36, 72 + i * 18, room.body[i], t.text, 1);
    }
    fill_rect(r, 34, 184, 412, 1, t.divider);
    char line[80];
    std::snprintf(line, sizeof line, "Compiled LRVN v1 scripts ready: %zu", museum.script_count());
    draw_text(r, 36, 198, line, museum.script_count() > 0 ? t.mint : t.gold, 1);
    draw_text(r, 36, 214, "Press Play on Home to resume from save.dat.", t.muted, 1);
}

}  // namespace

int main(int, char **) {
#ifdef __PSP__
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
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

    lr::ThemeId theme_id = lr::ThemeId::NightRabbit;
    bool animate_bg = true;
    bool clock_333 = true;
    lr::load_ui_prefs(data_dir, theme_id, animate_bg, clock_333);
    g_theme = &lr::get_theme(theme_id);

#ifdef __PSP__
    scePowerSetClockFrequency(clock_333 ? 333 : 222, clock_333 ? 333 : 222, clock_333 ? 166 : 111);
#endif

    lr::VnEngine vn(renderer, data_dir);
    lr::Museum museum(renderer, data_dir, collection_dir);
    lr::MusicPlayerState music_state;

    SDL_Texture *logo = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, kLogoW, kLogoH);
    if (logo != nullptr) {
        SDL_UpdateTexture(logo, nullptr, kLogoPixels, kLogoW * 4);
        SDL_SetTextureBlendMode(logo, SDL_BLENDMODE_BLEND);
    }

    std::vector<lr::StarPoint> stars;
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
            vn.set_light_theme(g_theme->light_ui);
            if (vn.backlog_open()) {
                if (pressed & kBtnUp) vn.scroll_backlog(1);
                if (pressed & kBtnDown) vn.scroll_backlog(-1);
                if (pressed & (kBtnSquare | kBtnBack | kBtnAccept)) vn.toggle_backlog();
            } else if (vn.choosing()) {
                if (pressed & kBtnUp) vn.move_choice(-1);
                if (pressed & kBtnDown) vn.move_choice(1);
                if (pressed & kBtnAccept) vn.advance();
                if (pressed & kBtnSquare) vn.toggle_backlog();
                if (pressed & kBtnBack) {
                    vn.save_progress();
                    vn.stop_audio();
                    screen = Screen::Main;
                }
            } else {
                if (pressed & kBtnAccept) vn.advance();
                if (pressed & kBtnTriangle) vn.toggle_ui();
                if (pressed & kBtnSquare) vn.toggle_backlog();
                if (pressed & kBtnL) vn.step_scenario(-1);
                if (pressed & kBtnR) vn.step_scenario(1);
                if (pressed & kBtnBack) {
                    vn.save_progress();
                    vn.stop_audio();
                    screen = Screen::Main;
                }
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
                    if (pressed & kBtnTriangle) music_state.cycle_filter();
                    const auto items = music_state.filtered_items(museum);
                    const int n = static_cast<int>(items.size());
                    if (n > 0) {
                        if (pressed & kBtnUp) music_state.sel = (music_state.sel + n - 1) % n;
                        if (pressed & kBtnDown) music_state.sel = (music_state.sel + 1) % n;
                        if (pressed & kBtnLeft) music_state.sel = std::max(0, music_state.sel - 7);
                        if (pressed & kBtnRight) music_state.sel = std::min(n - 1, music_state.sel + 7);
                        if (pressed & kBtnAccept) {
                            const lr::MuseumEntry &entry = *items[static_cast<std::size_t>(music_state.sel)];
                            if (vn.is_audio_playing() && vn.playing_label() == entry.name) {
                                vn.stop_audio();
                                music_state.play_start_ms = 0;
                            } else {
                                const bool ok = entry.is_se ? vn.play_file_se(entry.path, entry.name)
                                                            : vn.play_file_bgm(entry.path, entry.name);
                                if (ok) {
                                    music_state.play_start_ms = SDL_GetTicks();
                                    music_state.active_name = entry.name;
                                    music_state.active_is_se = entry.is_se;
                                }
                            }
                        }
                    }
                    if (pressed & kBtnSquare) {
                        vn.stop_audio();
                        music_state.play_start_ms = 0;
                    }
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
            if (pressed & kBtnUp) setting_sel = (setting_sel + 2) % 3;
            if (pressed & kBtnDown) setting_sel = (setting_sel + 1) % 3;
            if (pressed & (kBtnAccept | kBtnLeft | kBtnRight)) {
                if (setting_sel == 0 && (pressed & kBtnAccept)) {
                    clock_333 = !clock_333;
#ifdef __PSP__
                    scePowerSetClockFrequency(clock_333 ? 333 : 222, clock_333 ? 333 : 222, clock_333 ? 166 : 111);
#endif
                    lr::save_ui_prefs(data_dir, theme_id, animate_bg, clock_333);
                } else if (setting_sel == 1 && (pressed & kBtnAccept)) {
                    animate_bg = !animate_bg;
                    lr::save_ui_prefs(data_dir, theme_id, animate_bg, clock_333);
                } else if (setting_sel == 2) {
                    theme_id = lr::next_theme(theme_id);
                    g_theme = &lr::get_theme(theme_id);
                    lr::save_ui_prefs(data_dir, theme_id, animate_bg, clock_333);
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

        if (screen == Screen::Room && museum_sel == kRoomMusic) {
            lr::render_music_player_2000s(renderer, museum, vn, music_state, elapsed,
                                          theme_id == lr::ThemeId::SoraSky8Bit);
            SDL_RenderPresent(renderer);
            SDL_Delay(16);
            continue;
        }

        const auto &t = *g_theme;
        lr::draw_theme_background(renderer, t, stars, elapsed, animate_bg);

        if (screen == Screen::Main) {
            draw_title(renderer, 22, 18, "Luminous Rabbit", 2);
            draw_subtitle(renderer, 22, 38, "Yosuga no Sora  (PSP Engine v0.4.0)",
                          t.light_ui ? Color{240, 246, 255, 255} : t.muted);

            fill_rect(renderer, 22, 54, 232, 16, t.warn_bg);
            stroke_rect(renderer, 22, 54, 232, 16, t.warn);
            draw_text(renderer, 30, 58, "18+ NSFW / SENSITIVE THEMES", t.warn, 1);

            char play_label[64];
            if (vn.has_data())
                std::snprintf(play_label, sizeof play_label, "Play (%zu scene%s)", vn.scenario_count(),
                              vn.scenario_count() == 1 ? "" : "s");
            else
                std::snprintf(play_label, sizeof play_label, "Play (no data yet)");
            draw_button(renderer, 22, 86, 232, 28, play_label, main_sel == 0, t.accent);
            draw_button(renderer, 22, 122, 232, 28, "Digital Museum", main_sel == 1, t.lavender);
            draw_button(renderer, 22, 158, 232, 28, "Settings", main_sel == 2, t.gold);
            draw_button(renderer, 22, 194, 232, 28, "Exit", main_sel == 3, t.warn);

            fill_rect(renderer, 300, 54, 154, 154, t.logo_card_bg);
            stroke_rect(renderer, 300, 54, 154, 154, t.logo_card_border);
            if (logo != nullptr) {
                SDL_Rect dst{317, 71, 120, 120};
                SDL_RenderCopy(renderer, logo, nullptr, &dst);
            }
            draw_text(renderer, 314, 214, "provisional logo", t.muted, 1);

            draw_footer(renderer, 16, "D-Pad: Move   X: Open   START: Museum", kVersion);
        } else if (screen == Screen::Museum) {
            draw_title(renderer, 22, 16, "Digital Museum", 2);
            draw_subtitle(renderer, 22, 36, "No game files bundled - local PC data only",
                          t.light_ui ? Color{240, 246, 255, 255} : t.muted);

            for (int i = 0; i < kRoomCount; ++i) {
                const int col = i % 2;
                const int row = i / 2;
                draw_room_card(renderer, 22 + col * 224, 58 + row * 60, 212, 50, kRooms[i], i == museum_sel);
            }

            draw_footer(renderer, 16, "D-Pad: Select   X: Enter   O: Back");
        } else if (screen == Screen::Room) {
            const RoomInfo &room = kRooms[museum_sel];
            const Color accent = room_accent(room.accent_slot);
            fill_rect(renderer, 0, 0, kScreenW, 4, accent);
            draw_title(renderer, 22, 16, room.title, 2);
            draw_subtitle(renderer, 22, 36, room.subtitle, t.light_ui ? Color{240, 248, 255, 255} : accent);

            const char *footer = "L/R: Switch room   O: Back to Museum";
            if (museum_sel == kRoomHistory) {
                fill_rect(renderer, 22, 56, 436, 182, t.panel_bg);
                stroke_rect(renderer, 22, 56, 436, 182, accent);
                for (int i = 0; i < room.line_count; ++i) {
                    draw_text(renderer, 36, 72 + i * 19, room.body[i], t.text, 1);
                }
            } else if (museum_sel == kRoomGallery) {
                render_image_room(renderer, museum, museum.active_gallery(), museum.gallery_sel, museum.gallery_scroll,
                                  museum.gallery_chars_ ? "Sprites" : "BG / CG",
                                  "No converted images found in:", "  data/bg/  or  data/char/", accent);
                footer = "X: Full  []: BG/Char  L/R: Room  O: Back";
            } else if (museum_sel == kRoomScripts) {
                render_scripts_room(renderer, room, museum);
            } else if (museum_sel == kRoomStats) {
                render_stats_room(renderer, museum, vn, accent);
            } else if (museum_sel == kRoomCollection) {
                render_image_room(renderer, museum, museum.collection(), museum.collection_sel,
                                  museum.collection_scroll, "Collection", "Put your own box/manual/disc scans in:",
                                  "  ms0:/PSP/GAME/LuminousRabbit/collection/", accent);
                footer = "Up/Dn: Select  X: Full  L/R: Room  O: Back";
            }

            draw_footer(renderer, 14, footer);
        } else if (screen == Screen::PlayNotice) {
            draw_title(renderer, 22, 18, "VN Engine Status", 2);
            fill_rect(renderer, 22, 58, 436, 164, t.panel_bg);
            stroke_rect(renderer, 22, 58, 436, 164, t.accent);
            draw_text(renderer, 36, 76, "No converted game data found in:", t.muted, 1);
            draw_text(renderer, 36, 94, "  ms0:/PSP/GAME/LuminousRabbit/data/", t.gold, 1);
            draw_text(renderer, 36, 122, "How to generate your local data:", t.accent, 1);
            draw_text(renderer, 36, 140, "  1. Run tools/kag_compile.py on your PC copy", t.text, 1);
            draw_text(renderer, 36, 158, "  2. Run tools/build_psp_data.py -> data/", t.text, 1);
            draw_text(renderer, 36, 176, "  3. Copy data/ beside EBOOT.PBP on PSP", t.text, 1);
            draw_footer(renderer, 16, "X / O: Back");
        } else if (screen == Screen::Settings) {
            draw_title(renderer, 22, 18, "Settings", 2);
            draw_button(renderer, 22, 62, 344, 30, clock_333 ? "CPU Clock: 333 MHz (Fast)" : "CPU Clock: 222 MHz (Stock)",
                        setting_sel == 0, t.accent);
            draw_button(renderer, 22, 100, 344, 30,
                        t.light_ui ? (animate_bg ? "Sky clouds & sparkles: ON" : "Sky clouds & sparkles: OFF")
                                   : (animate_bg ? "Background stars: ON" : "Background stars: OFF"),
                        setting_sel == 1, t.lavender);

            char theme_buf[64];
            std::snprintf(theme_buf, sizeof theme_buf, "Appearance: < %s >", t.name);
            draw_button(renderer, 22, 138, 344, 30, theme_buf, setting_sel == 2, t.gold);

            // Clean mini theme preview swatch card on the right
            fill_rect(renderer, 380, 62, 78, 106, t.panel_bg);
            stroke_rect(renderer, 380, 62, 78, 106, t.accent);
            if (t.light_ui) {
                fill_rect(renderer, 386, 68, 66, 22, {34, 72, 174, 255});
                fill_rect(renderer, 386, 90, 66, 22, {70, 128, 226, 255});
                fill_rect(renderer, 386, 112, 66, 22, {154, 196, 250, 255});
                fill_rect(renderer, 386, 134, 66, 14, {255, 255, 255, 255});
                fill_rect(renderer, 396, 108, 42, 8, {255, 255, 255, 235});
                fill_rect(renderer, 404, 116, 28, 4, {140, 146, 224, 190});
            } else {
                fill_rect(renderer, 386, 68, 66, 40, {11, 16, 36, 255});
                fill_rect(renderer, 386, 108, 66, 40, {22, 18, 46, 255});
                fill_rect(renderer, 400, 82, 4, 4, {220, 234, 255, 240});
                fill_rect(renderer, 428, 100, 4, 4, {196, 152, 255, 220});
                fill_rect(renderer, 412, 126, 2, 2, {120, 198, 255, 240});
            }
            draw_text(renderer, 388, 153, t.light_ui ? "8-BIT" : "NIGHT", t.muted, 1);

            fill_rect(renderer, 22, 184, 436, 46, t.panel_bg);
            stroke_rect(renderer, 22, 184, 436, 46, t.btn_border_idle);
            draw_text(renderer, 34, 194, "Zero copyrighted assets are stored in git.", t.muted, 1);
            draw_text(renderer, 34, 210, "Settings saved to data/ui.cfg automatically.", t.muted, 1);

            draw_footer(renderer, 16, "D-Pad: Select   X/</>: Change   O: Back");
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
