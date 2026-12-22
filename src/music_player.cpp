#include "music_player.hpp"

#include "font8x8.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace lr {
namespace {

constexpr int kScreenW = 480;
constexpr int kScreenH = 272;

struct Col {
    std::uint8_t r, g, b, a;
};

void set_c(SDL_Renderer *r, Col c) { SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a); }

void fill(SDL_Renderer *r, int x, int y, int w, int h, Col c) {
    if (w <= 0 || h <= 0) return;
    SDL_Rect rc{x, y, w, h};
    set_c(r, c);
    SDL_RenderFillRect(r, &rc);
}

void stroke(SDL_Renderer *r, int x, int y, int w, int h, Col c) {
    SDL_Rect rc{x, y, w, h};
    set_c(r, c);
    SDL_RenderDrawRect(r, &rc);
}

void hline(SDL_Renderer *r, int x, int y, int w, Col c) { fill(r, x, y, w, 1, c); }
void vline(SDL_Renderer *r, int x, int y, int h, Col c) { fill(r, x, y, 1, h, c); }

void draw_text(SDL_Renderer *r, int x, int y, const char *text, Col c, int scale = 1) {
    set_c(r, c);
    int cx = x;
    for (const char *p = text; *p != '\0'; ++p) {
        const unsigned char ch = static_cast<unsigned char>(*p);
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

void draw_text_shadow(SDL_Renderer *r, int x, int y, const char *text, Col c, Col shadow, int scale = 1) {
    draw_text(r, x + 1, y + 1, text, shadow, scale);
    draw_text(r, x, y, text, c, scale);
}

std::string trunc(const std::string &s, std::size_t max_len) {
    if (s.size() <= max_len) return s;
    if (max_len <= 2) return s.substr(0, max_len);
    return s.substr(0, max_len - 2) + "..";
}

Col lerp_col(Col a, Col b, float t) {
    t = std::max(0.f, std::min(1.f, t));
    return {
        static_cast<std::uint8_t>(a.r + (b.r - a.r) * t),
        static_cast<std::uint8_t>(a.g + (b.g - a.g) * t),
        static_cast<std::uint8_t>(a.b + (b.b - a.b) * t),
        static_cast<std::uint8_t>(a.a + (b.a - a.a) * t),
    };
}

void draw_cloud(SDL_Renderer *r, int cx, int cy, int w, float alpha_mul) {
    const std::uint8_t a_top = static_cast<std::uint8_t>(230 * alpha_mul);
    const std::uint8_t a_mid = static_cast<std::uint8_t>(205 * alpha_mul);
    const std::uint8_t a_shd = static_cast<std::uint8_t>(110 * alpha_mul);
    // Fluffy layered summer cumulus cloud built from crisp rounded bars.
    fill(r, cx - w / 2 + 8, cy - 10, w - 16, 10, {255, 255, 255, a_top});
    fill(r, cx - w / 3 + 6, cy - 18, w / 2, 10, {255, 255, 255, a_top});
    fill(r, cx - w / 6, cy - 23, w / 3 - 4, 8, {255, 255, 255, a_top});
    fill(r, cx - w / 2, cy - 3, w, 11, {245, 252, 255, a_mid});
    fill(r, cx - w / 2 + 4, cy + 7, w - 8, 5, {194, 224, 245, a_shd});
}

void draw_landscape(SDL_Renderer *r, float elapsed, bool is_playing, bool sora_sky) {
    if (sora_sky) {
        // Vibrant 8-bit cobalt/cerulean/periwinkle-dithered sky for Sora Sky theme
        static const Col kSkyBands[] = {
            {34, 72, 174, 255},
            {48, 98, 204, 255},
            {72, 130, 228, 255},
            {112, 166, 244, 255},
            {170, 204, 252, 255},
            {226, 238, 255, 255},
        };
        constexpr int kPix = 4;
        for (int y = 0; y < 178; y += kPix) {
            const int band = std::min(5, y / 30);
            const int in_band = y % 30;
            fill(r, 0, y, kScreenW, kPix, kSkyBands[band]);
            if (in_band >= 22 && band < 5) {
                const int ri = y / kPix;
                for (int x = 0; x < kScreenW; x += kPix) {
                    if ((ri + x / kPix) % 2 == 0) fill(r, x, y, kPix, kPix, kSkyBands[band + 1]);
                }
            }
        }
    } else {
        // Serene Japanese summer sky gradient: azure -> pale sunlit horizon
        for (int y = 0; y < 178; y += 2) {
            const float t = static_cast<float>(y) / 178.f;
            const Col sky = (t < 0.65f) ? lerp_col({72, 152, 224, 255}, {148, 206, 245, 255}, t / 0.65f)
                                        : lerp_col({148, 206, 245, 255}, {232, 247, 246, 255}, (t - 0.65f) / 0.35f);
            fill(r, 0, y, kScreenW, 2, sky);
        }
    }

    // Soft round sunlit glow tucked cleanly above the right hills
    auto fill_circle = [&](int cx, int cy, int rad, Col c) {
        set_c(r, c);
        for (int dy = -rad; dy <= rad; ++dy) {
            const int dx = static_cast<int>(std::sqrt(static_cast<float>(rad * rad - dy * dy)));
            SDL_Rect span{cx - dx, cy + dy, dx * 2, 1};
            SDL_RenderFillRect(r, &span);
        }
    };
    fill_circle(292, 34, 34, {255, 252, 224, 24});
    fill_circle(292, 34, 24, {255, 252, 224, 36});
    fill_circle(292, 34, 15, {255, 254, 236, 72});
    fill_circle(292, 34, 9, {255, 255, 246, 140});

    // Drifting summer cumulus clouds
    const float drift1 = std::fmod(elapsed * 4.5f, 620.f);
    const float drift2 = std::fmod(elapsed * 2.8f + 260.f, 620.f);
    const float drift3 = std::fmod(elapsed * 3.5f + 460.f, 620.f);
    draw_cloud(r, static_cast<int>(drift1) - 70, 56, 98, 0.92f);
    draw_cloud(r, static_cast<int>(drift2) - 70, 72, 128, 0.85f);
    draw_cloud(r, static_cast<int>(drift3) - 70, 44, 76, 0.72f);

    // Distant hazy blue-green mountain range (layer 1)
    for (int x = 0; x < kScreenW; x += 2) {
        const float fx = static_cast<float>(x);
        const float h = 34.f + 16.f * std::sin(fx * 0.014f + 0.6f) + 9.f * std::sin(fx * 0.031f + 2.1f);
        const int top = 166 - static_cast<int>(h);
        fill(r, x, top, 2, kScreenH - top, {120, 174, 152, 255});
        fill(r, x, top, 2, 3, {154, 200, 180, 255});
    }

    // Mid-ground lush Japanese countryside hills (layer 2)
    for (int x = 0; x < kScreenW; x += 2) {
        const float fx = static_cast<float>(x);
        const float h = 24.f + 13.f * std::sin(fx * 0.019f + 2.4f) + 6.f * std::cos(fx * 0.044f);
        const int top = 186 - static_cast<int>(h);
        fill(r, x, top, 2, kScreenH - top, {78, 146, 92, 255});
        fill(r, x, top, 2, 4, {104, 176, 108, 255});
    }

    // Foreground sunlit meadow / rice-paddy green field (layer 3)
    for (int y = 188; y < kScreenH; y += 2) {
        const float t = static_cast<float>(y - 188) / static_cast<float>(kScreenH - 188);
        fill(r, 0, y, kScreenW, 2, lerp_col({98, 168, 86, 255}, {44, 104, 58, 255}, t));
    }

    // Gentle sunlit rice-field terrace lines
    for (int i = 0; i < 4; ++i) {
        const int ry = 200 + i * 16;
        hline(r, 0, ry, kScreenW, {140, 204, 118, static_cast<std::uint8_t>(90 - i * 15)});
    }

    // Subtle swaying grass blades along the bottom rim
    for (int x = 6; x < kScreenW; x += 14) {
        const float sway = std::sin(elapsed * 2.2f + static_cast<float>(x) * 0.13f) * (is_playing ? 2.8f : 1.5f);
        const int h = 10 + (x * 7) % 10;
        const int bx = x;
        const int by = kScreenH - 22;
        fill(r, bx, by - h / 2, 2, h / 2, {56, 126, 66, 175});
        fill(r, bx + static_cast<int>(sway), by - h, 2, h / 2 + 1, {126, 198, 102, 185});
    }

    // Floating sunlit pollen / piano sparkles
    const int mote_count = is_playing ? 22 : 12;
    for (int i = 0; i < mote_count; ++i) {
        const float px = std::fmod(static_cast<float>(i * 73 + 19) + elapsed * (4.f + (i % 4) * 2.f),
                                   static_cast<float>(kScreenW));
        const float py = 62.f + static_cast<float>((i * 41) % 168) +
                         std::sin(elapsed * (1.2f + (i % 3) * 0.4f) + i) * 8.f;
        const float pulse = 0.35f + 0.65f * (0.5f + 0.5f * std::sin(elapsed * 2.8f + i * 1.1f));
        const int sz = (i % 4 == 0) ? 3 : 2;
        fill(r, static_cast<int>(px), static_cast<int>(py), sz, sz,
             {255, 255, 224, static_cast<std::uint8_t>(pulse * (is_playing ? 220.f : 145.f))});
    }
}

void draw_metallic_panel(SDL_Renderer *r, int x, int y, int w, int h) {
    // Soft translucent shadow
    fill(r, x + 3, y + 4, w, h, {18, 48, 42, 95});
    // Brushed pearl-silver 2000s casing gradient
    for (int dy = 0; dy < h; dy += 2) {
        const float t = static_cast<float>(dy) / static_cast<float>(h);
        const Col body = lerp_col({244, 249, 252, 238}, {202, 218, 226, 236}, t);
        fill(r, x, y + dy, w, 2, body);
    }
    // Crisp Y2K top shine & bottom bevel
    hline(r, x + 1, y + 1, w - 2, {255, 255, 255, 245});
    hline(r, x + 1, y + h - 2, w - 2, {146, 168, 182, 235});
    vline(r, x + 1, y + 1, h - 2, {255, 255, 255, 215});
    vline(r, x + w - 2, y + 1, h - 2, {158, 178, 192, 220});
    stroke(r, x, y, w, h, {94, 128, 134, 210});
}

void draw_lcd_and_piano(SDL_Renderer *r, int dx, int dy, int dw, const std::string &title, bool is_playing,
                        bool is_se, std::uint32_t elapsed_sec, float anim_t) {
    const int lx = dx + 10;
    const int ly = dy + 22;
    const int lw = dw - 20;
    const int lh = 76;

    // Recessed bezel
    fill(r, lx - 2, ly - 2, lw + 4, lh + 4, {126, 148, 158, 240});
    hline(r, lx - 2, ly + lh + 2, lw + 4, {255, 255, 255, 220});
    // Backlit deep-teal Y2K LCD screen
    for (int sy = 0; sy < lh; sy += 2) {
        const float t = static_cast<float>(sy) / static_cast<float>(lh);
        fill(r, lx, ly + sy, lw, 2, lerp_col({18, 44, 48, 250}, {12, 30, 34, 250}, t));
    }
    // Glossy glass reflection strip on top
    fill(r, lx + 1, ly + 1, lw - 2, 14, {255, 255, 255, 20});
    // Subtle LCD scanlines
    for (int sy = ly + 3; sy < ly + lh; sy += 4) {
        hline(r, lx, sy, lw, {255, 255, 255, 7});
    }
    stroke(r, lx, ly, lw, lh, {46, 98, 96, 220});

    // Status pill & MM:SS timer
    const char *st = is_playing ? (is_se ? "SFX " : "PLAY") : "STOP";
    const Col st_col = is_playing ? (is_se ? Col{255, 224, 130, 255} : Col{124, 246, 184, 255})
                                  : Col{172, 198, 202, 255};
    fill(r, lx + 8, ly + 7, 38, 12, is_playing ? Col{36, 92, 74, 240} : Col{32, 54, 58, 240});
    stroke(r, lx + 8, ly + 7, 38, 12, st_col);
    draw_text(r, lx + 11, ly + 9, st, st_col, 1);

    if (is_playing) {
        char timer[16];
        std::snprintf(timer, sizeof timer, "%02u:%02u", static_cast<unsigned>(elapsed_sec / 60u),
                      static_cast<unsigned>(elapsed_sec % 60u));
        draw_text(r, lx + lw - 48, ly + 9, timer, {164, 250, 206, 255}, 1);
    } else {
        draw_text(r, lx + lw - 48, ly + 9, "--:--", {112, 144, 148, 255}, 1);
    }

    // Track title inside LCD
    const std::string show_title = title.empty() ? "Select a track" : trunc(title, 24);
    draw_text(r, lx + 8, ly + 25, show_title.c_str(), {236, 255, 244, 255}, 1);

    // 16-band serene piano-wave LCD spectrum analyzer (centered symmetrically)
    const int bar_count = 16;
    const int bar_step = 13;
    const int eq_start_x = lx + (lw - bar_count * bar_step) / 2 + 1;
    const int base_y = ly + lh - 6;
    const int max_h = 28;
    for (int i = 0; i < bar_count; ++i) {
        int h = 2;
        if (is_playing) {
            const float fi = static_cast<float>(i);
            const float wave1 = 0.5f + 0.5f * std::sin(anim_t * (is_se ? 9.f : 3.2f) + fi * 0.55f);
            const float wave2 = 0.5f + 0.5f * std::sin(anim_t * (is_se ? 13.f : 1.9f) - fi * 0.35f);
            const float arch = 1.0f - std::fabs(fi - 7.5f) / 10.5f;
            h = 3 + static_cast<int>((0.25f + 0.75f * arch) * (0.45f * wave1 + 0.55f * wave2) * max_h);
        }
        const int bx = eq_start_x + i * bar_step;
        for (int seg = 0; seg < h; seg += 3) {
            const float ratio = static_cast<float>(seg) / static_cast<float>(max_h);
            const Col seg_c = is_playing
                                  ? lerp_col({84, 224, 168, 235}, {210, 255, 198, 250}, ratio)
                                  : Col{48, 86, 86, 180};
            fill(r, bx, base_y - seg - 2, bar_step - 3, 2, seg_c);
        }
    }

    // Mini piano keyboard strip below LCD (14 white keys + black keys)
    const int kx = dx + 10;
    const int ky = ly + lh + 10;
    const int kw = dw - 20;
    const int kh = 28;
    constexpr int kWhite = 14;
    const int key_w = kw / kWhite;
    const int start_x = kx + (kw - key_w * kWhite) / 2;

    // Frame
    fill(r, start_x - 2, ky - 2, key_w * kWhite + 4, kh + 4, {84, 108, 114, 220});

    // Gentle melodic pressed-key index when playing BGM
    const int active_k1 = is_playing ? static_cast<int>(anim_t * 2.1f) % kWhite : -1;
    const int active_k2 = is_playing ? (static_cast<int>(anim_t * 1.4f) + 4) % kWhite : -1;
    const int active_k3 = is_playing ? (static_cast<int>(anim_t * 1.0f) + 9) % kWhite : -1;

    for (int k = 0; k < kWhite; ++k) {
        const bool lit = (k == active_k1 || k == active_k2 || (!is_se && k == active_k3));
        const Col wc = lit ? Col{176, 246, 214, 255} : Col{248, 252, 250, 255};
        fill(r, start_x + k * key_w, ky, key_w - 1, kh, wc);
        if (lit) hline(r, start_x + k * key_w, ky + kh - 3, key_w - 1, {72, 198, 148, 255});
    }
    // Black keys pattern (C#, D#, skip E, F#, G#, A#, skip B)
    static const bool kHasBlack[7] = {true, true, false, true, true, true, false};
    for (int k = 0; k < kWhite - 1; ++k) {
        if (!kHasBlack[k % 7]) continue;
        const int bx = start_x + (k + 1) * key_w - key_w / 3;
        fill(r, bx, ky, std::max(4, key_w * 2 / 3 - 1), kh * 3 / 5, {30, 48, 52, 255});
        hline(r, bx + 1, ky + 1, std::max(2, key_w * 2 / 3 - 3), {72, 102, 108, 180});
    }
}

void draw_transport_bar(SDL_Renderer *r, int dx, int dy, int dw, bool is_playing, float anim_t,
                        const char *filter_label) {
    const int py = dy + 144;
    const int bar_x = dx + 12;
    const int bar_w = dw - 24;

    // 2000s glossy aqua progress groove
    fill(r, bar_x, py, bar_w, 5, {146, 174, 180, 235});
    stroke(r, bar_x, py, bar_w, 5, {104, 134, 140, 210});
    if (is_playing) {
        const float p = std::fmod(anim_t * 0.08f, 1.0f);
        const int fill_w = std::max(8, static_cast<int>(p * (bar_w - 2)));
        fill(r, bar_x + 1, py + 1, fill_w, 3, {62, 198, 148, 255});
        fill(r, bar_x + fill_w - 3, py - 2, 7, 9, {255, 255, 255, 250});
        stroke(r, bar_x + fill_w - 3, py - 2, 7, 9, {46, 152, 118, 255});
    }

    // Tactile silver transport buttons
    const int by = py + 12;
    auto btn = [&](int x, int w, const char *lbl, bool accent_on) {
        fill(r, x, by, w, 18, accent_on ? Col{74, 186, 140, 250} : Col{226, 236, 240, 250});
        hline(r, x + 1, by + 1, w - 2, {255, 255, 255, 220});
        stroke(r, x, by, w, 18, accent_on ? Col{32, 112, 84, 245} : Col{112, 140, 148, 230});
        const int tx = x + (w - static_cast<int>(std::strlen(lbl)) * 8) / 2;
        draw_text(r, tx, by + 5, lbl, accent_on ? Col{255, 255, 255, 255} : Col{42, 68, 72, 255}, 1);
    };

    btn(dx + 12, 34, "<<", false);
    btn(dx + 52, 64, is_playing ? "STOP" : "PLAY", is_playing);
    btn(dx + 122, 34, ">>", false);

    // Filter pill on the right of the deck
    char fbuf[16];
    std::snprintf(fbuf, sizeof fbuf, "%s", filter_label);
    btn(dx + dw - 62, 50, fbuf, false);
}

void draw_playlist(SDL_Renderer *r, int px, int py, int pw, int ph,
                   const std::vector<const MuseumEntry *> &items, MusicPlayerState &state,
                   const std::string &playing_name, const Museum &museum, float anim_t) {
    // Translucent frosted glass panel so green hills glow gently through
    fill(r, px + 3, py + 4, pw, ph, {18, 48, 42, 70});
    fill(r, px, py, pw, ph, {244, 252, 250, 214});
    hline(r, px + 1, py + 1, pw - 2, {255, 255, 255, 245});
    stroke(r, px, py, pw, ph, {88, 138, 132, 210});

    // Header
    char hdr[48];
    if (items.empty()) {
        std::snprintf(hdr, sizeof hdr, "%s (0)", state.filter_label());
    } else {
        std::snprintf(hdr, sizeof hdr, "%s %d/%zu", state.filter_label(), state.sel + 1, items.size());
    }
    draw_text(r, px + 10, py + 8, hdr, {34, 78, 76, 255}, 1);
    char counts[32];
    std::snprintf(counts, sizeof counts, "%zuB/%zuS", museum.bgm_count(), museum.se_count());
    draw_text(r, px + pw - static_cast<int>(std::strlen(counts)) * 8 - 10, py + 8, counts, {88, 128, 122, 255}, 1);
    hline(r, px + 8, py + 21, pw - 16, {164, 198, 192, 210});

    if (items.empty()) {
        draw_text(r, px + 16, py + 62, "No .ogg tracks found", {72, 108, 102, 255}, 1);
        draw_text(r, px + 16, py + 80, "in data/bgm/ or se/", {92, 126, 120, 255}, 1);
        return;
    }

    constexpr int kRows = 7;
    clamp_scroll(state.sel, state.scroll, static_cast<int>(items.size()), kRows);

    for (int row = 0; row < kRows; ++row) {
        const int idx = state.scroll + row;
        if (idx >= static_cast<int>(items.size())) break;
        const MuseumEntry &item = *items[static_cast<std::size_t>(idx)];
        const bool is_sel = (idx == state.sel);
        const bool is_now = (!playing_name.empty() && playing_name == item.name);
        const int ry = py + 27 + row * 21;

        if (is_sel) {
            fill(r, px + 6, ry - 2, pw - 18, 18, {72, 178, 134, 215});
            hline(r, px + 6, ry - 2, pw - 18, {162, 238, 200, 215});
        } else if (is_now) {
            fill(r, px + 6, ry - 2, pw - 18, 18, {196, 238, 218, 185});
        }

        const char *tag = item.is_se ? "SE " : "BGM";
        const Col tag_col = is_sel ? Col{246, 255, 248, 255}
                                   : (item.is_se ? Col{176, 124, 42, 255} : Col{42, 126, 148, 255});
        const Col name_col = is_sel ? Col{255, 255, 255, 255} : Col{28, 56, 58, 255};
        draw_text(r, px + 10, ry + 3, tag, tag_col, 1);
        draw_text(r, px + 40, ry + 3, trunc(item.name, 14).c_str(), name_col, 1);

        if (is_now) {
            const char *note = (static_cast<int>(anim_t * 3.f) % 2 == 0) ? ">" : "*";
            draw_text(r, px + pw - 24, ry + 3, note, is_sel ? Col{255, 255, 255, 255} : Col{32, 146, 102, 255}, 1);
        }
    }

    // Slim Y2K scrollbar
    const int count = static_cast<int>(items.size());
    if (count > kRows) {
        const int sx = px + pw - 8;
        const int sy = py + 26;
        const int sh = kRows * 21 - 4;
        fill(r, sx, sy, 4, sh, {186, 216, 210, 200});
        const int thumb_h = std::max(12, sh * kRows / count);
        const int thumb_y = sy + (sh - thumb_h) * state.scroll / (count - kRows);
        fill(r, sx, thumb_y, 4, thumb_h, {62, 168, 128, 245});
    }
}

}  // namespace

void MusicPlayerState::cycle_filter() {
    if (filter == AudioFilter::All) filter = AudioFilter::Bgm;
    else if (filter == AudioFilter::Bgm) filter = AudioFilter::Se;
    else filter = AudioFilter::All;
    sel = 0;
    scroll = 0;
}

const char *MusicPlayerState::filter_label() const {
    if (filter == AudioFilter::Bgm) return "BGM";
    if (filter == AudioFilter::Se) return "SE";
    return "ALL";
}

std::vector<const MuseumEntry *> MusicPlayerState::filtered_items(const Museum &museum) const {
    std::vector<const MuseumEntry *> out;
    const auto &all = museum.audio();
    out.reserve(all.size());
    for (const MuseumEntry &e : all) {
        if (filter == AudioFilter::Bgm && e.is_se) continue;
        if (filter == AudioFilter::Se && !e.is_se) continue;
        out.push_back(&e);
    }
    return out;
}

void render_music_player_2000s(SDL_Renderer *r, const Museum &museum, const VnEngine &vn, MusicPlayerState &state,
                               float elapsed, bool sora_sky) {
    const bool is_playing = vn.is_audio_playing();
    const std::string playing_name = is_playing ? vn.playing_label() : std::string();
    std::uint32_t elapsed_sec = 0;
    if (is_playing && state.play_start_ms > 0) {
        elapsed_sec = (SDL_GetTicks() - state.play_start_ms) / 1000u;
    }

    draw_landscape(r, elapsed, is_playing, sora_sky);

    // Header band blending with bright summer sky
    draw_text_shadow(r, 18, 12, "Music & SFX", {255, 255, 255, 255}, {32, 82, 126, 175}, 2);
    draw_text_shadow(r, 18, 32, "Summer Piano Player", {238, 252, 246, 255}, {28, 84, 112, 170}, 1);

    // Small 2000s top-right badge showing live track state
    const char *badge_lbl = is_playing ? "AUDIO: ON" : "2000s DECK";
    fill(r, 344, 16, 118, 18, {255, 255, 255, 210});
    stroke(r, 344, 16, 118, 18, {86, 146, 142, 215});
    const int badge_tx = 344 + (118 - static_cast<int>(std::strlen(badge_lbl)) * 8) / 2;
    draw_text(r, badge_tx, 21, badge_lbl, is_playing ? Col{36, 146, 102, 255} : Col{54, 96, 106, 255}, 1);

    // Left: 2000s Metallic Piano Player Deck
    constexpr int dx = 18, dy = 52, dw = 242, dh = 188;
    draw_metallic_panel(r, dx, dy, dw, dh);
    // Tiny brand label engraved along top bezel
    draw_text(r, dx + 10, dy + 8, "LUMINOUS SOUND", {78, 112, 118, 255}, 1);
    draw_text(r, dx + dw - 42, dy + 8, "OGG", {58, 146, 118, 255}, 1);

    const auto items = state.filtered_items(museum);
    if (!items.empty()) {
        state.sel = std::max(0, std::min(state.sel, static_cast<int>(items.size()) - 1));
    } else {
        state.sel = 0;
    }

    const std::string lcd_title = !playing_name.empty()
                                      ? playing_name
                                      : (!items.empty() ? items[static_cast<std::size_t>(state.sel)]->name : "");
    draw_lcd_and_piano(r, dx, dy, dw, lcd_title, is_playing, state.active_is_se, elapsed_sec, elapsed);
    draw_transport_bar(r, dx, dy, dw, is_playing, elapsed, state.filter_label());

    // Right: Frosted-glass Playlist
    draw_playlist(r, 270, 52, 192, 188, items, state, playing_name, museum, elapsed);

    // Bottom translucent forest-glass footer bar
    fill(r, 0, kScreenH - 22, kScreenW, 22, {18, 46, 40, 215});
    hline(r, 0, kScreenH - 22, kScreenW, {120, 198, 152, 165});
    draw_text(r, 10, kScreenH - 15, "X:Play  []:Stop  /\\:Filter  L/R:Room  O:Back", {232, 248, 240, 255}, 1);
}

}  // namespace lr
