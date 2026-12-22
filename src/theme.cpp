#include "theme.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <string>

namespace lr {
namespace {

constexpr int kScreenW = 480;
constexpr int kScreenH = 272;

void set_c(SDL_Renderer *r, UiColor c) { SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a); }

void fill_r(SDL_Renderer *r, int x, int y, int w, int h, UiColor c) {
    if (w <= 0 || h <= 0) return;
    SDL_Rect rc{x, y, w, h};
    set_c(r, c);
    SDL_RenderFillRect(r, &rc);
}

const UiTheme kNightTheme{
    ThemeId::NightRabbit,
    "Night Rabbit",
    "Twilight stars",
    false,
    {11, 16, 36, 255},
    {22, 18, 46, 255},
    {242, 245, 255, 255},
    {8, 12, 26, 0},
    {242, 245, 255, 255},
    {166, 178, 212, 255},
    {120, 198, 255, 255},
    {196, 152, 255, 255},
    {255, 224, 130, 255},
    {118, 226, 168, 255},
    {255, 132, 112, 255},
    {62, 24, 30, 220},
    {16, 22, 46, 232},
    {19, 27, 56, 220},
    {36, 52, 98, 245},
    {54, 72, 120, 200},
    {62, 82, 134, 150},
    {44, 56, 102, 235},
    {62, 78, 126, 160},
    {8, 10, 22, 240},
    {8, 12, 28, 210},
    {166, 178, 212, 255},
    {120, 198, 255, 255},
    {13, 19, 36, 235},
    {92, 122, 184, 180},
};

const UiTheme kSoraSkyTheme{
    ThemeId::SoraSky8Bit,
    "Sora Sky 8-Bit",
    "Blue summer sky",
    true,
    {40, 84, 184, 255},
    {228, 240, 255, 255},
    {255, 255, 255, 255},
    {28, 58, 136, 195},
    {22, 35, 62, 255},
    {72, 96, 146, 255},
    {44, 102, 212, 255},
    {112, 108, 214, 255},
    {198, 138, 28, 255},
    {26, 138, 98, 255},
    {184, 42, 66, 255},
    {255, 240, 244, 235},
    {248, 251, 255, 224},
    {246, 250, 255, 218},
    {44, 102, 212, 238},
    {34, 43, 66, 210},
    {108, 144, 214, 200},
    {198, 220, 250, 245},
    {148, 178, 228, 180},
    {216, 230, 252, 240},
    {22, 48, 108, 222},
    {236, 244, 255, 255},
    {166, 214, 255, 255},
    {248, 251, 255, 236},
    {44, 102, 212, 215},
};

// Classic 8-bit 6-band azure/cobalt/lavender-white summer sky with 2x2 pixel dithering
void draw_pixel_sky_8bit(SDL_Renderer *r, float time, bool animate) {
    static const UiColor kBands[] = {
        {34, 72, 174, 255},   // deep cobalt zenith
        {48, 98, 204, 255},   // rich royal blue
        {70, 128, 226, 255},  // bright cerulean
        {104, 162, 242, 255}, // summer sky blue
        {154, 196, 250, 255}, // airy pale blue
        {214, 232, 255, 255}, // sunlit white-blue horizon
        {240, 246, 255, 255}, // glowing horizon mist
    };
    constexpr int kNumBands = static_cast<int>(sizeof(kBands) / sizeof(kBands[0]));
    constexpr int kBandH = 40;
    constexpr int kPix = 4;  // crisp 8-bit pixel block size

    for (int y = 0; y < kScreenH; y += kPix) {
        const int band = std::min(kNumBands - 1, y / kBandH);
        const int in_band = y % kBandH;
        const bool dither_zone = (in_band >= kBandH - 12 && band < kNumBands - 1);
        fill_r(r, 0, y, kScreenW, kPix, kBands[band]);
        if (dither_zone) {
            const int row_idx = y / kPix;
            const int density = (in_band - (kBandH - 12)) / kPix;  // 0, 1, 2
            for (int x = 0; x < kScreenW; x += kPix) {
                const int col_idx = x / kPix;
                const bool place = (density == 0 && ((row_idx + col_idx) % 4 == 0)) ||
                                   (density == 1 && ((row_idx + col_idx) % 2 == 0)) ||
                                   (density >= 2 && ((row_idx + col_idx) % 4 != 0));
                if (place) fill_r(r, x, y, kPix, kPix, kBands[band + 1]);
            }
        }
    }

    if (!animate) return;

    // Sweeping diagonal 8-bit sunlit cloud streaks (pure procedural pixel blocks)
    auto draw_cloud_cluster = [&](int cx, int cy, int width, int height, bool has_lavender) {
        // Lavender-periwinkle underside shadow (inspired by bright anime summer skies)
        if (has_lavender) {
            fill_r(r, cx - width / 2 + 8, cy + height / 2 - 4, width - 8, 8, {140, 146, 224, 185});
            fill_r(r, cx - width / 3 + 12, cy + height / 2 + 4, width / 2, 4, {124, 134, 214, 150});
        }
        // Soft sky-blue lower cloud body
        fill_r(r, cx - width / 2 + 4, cy + 4, width - 8, height / 2, {206, 224, 252, 230});
        // Crisp 8-bit stepped pure-white sunlit cloud puffs
        fill_r(r, cx - width / 2, cy, width, height / 2, {255, 255, 255, 240});
        fill_r(r, cx - width / 2 + 12, cy - 8, width * 2 / 3, 8, {255, 255, 255, 245});
        fill_r(r, cx - width / 4 + 8, cy - 16, width / 3, 8, {255, 255, 255, 250});
        fill_r(r, cx - width / 4 + 16, cy - 20, width / 6, 4, {255, 255, 255, 255});
    };

    const float s1 = std::fmod(time * 5.0f, 660.f);
    const float s2 = std::fmod(time * 3.2f + 290.f, 660.f);
    const float s3 = std::fmod(time * 2.2f + 500.f, 660.f);

    // Subtle slanted 8-bit wind contrails sweeping upward right
    const float w_off = std::fmod(time * 6.0f, 180.f);
    for (int i = 0; i < 18; ++i) {
        const int tx = 40 + i * 16 - static_cast<int>(w_off * 0.2f);
        const int ty = 128 - i * 4;
        fill_r(r, tx, ty, 12, 4, {255, 255, 255, static_cast<std::uint8_t>(110 - i * 4)});
        fill_r(r, tx + 110, ty + 28, 12, 4, {236, 244, 255, static_cast<std::uint8_t>(90 - i * 4)});
    }

    draw_cloud_cluster(static_cast<int>(s3) - 90, 62, 112, 24, true);
    draw_cloud_cluster(static_cast<int>(s1) - 90, 148, 148, 28, true);
    draw_cloud_cluster(static_cast<int>(s2) - 90, 212, 184, 32, true);

    // Crisp horizon bank along the bottom
    for (int x = 0; x < kScreenW; x += 28) {
        const int h = 16 + ((x * 5) % 16);
        fill_r(r, x, kScreenH - 22 - h, 32, h, {246, 250, 255, 220});
        fill_r(r, x + 4, kScreenH - 22 - h - 4, 20, 4, {255, 255, 255, 235});
    }

    // Subtle 8-bit white diamond sparkles drifting across the sky
    for (int i = 0; i < 10; ++i) {
        const float pulse = 0.35f + 0.65f * (0.5f + 0.5f * std::sin(time * (1.8f + (i % 3) * 0.5f) + i * 1.4f));
        const int sx = (i * 97 + 24) % (kScreenW - 12);
        const int sy = (i * 53 + 18) % 190;
        const std::uint8_t a = static_cast<std::uint8_t>(pulse * 210.f);
        fill_r(r, sx, sy, 2, 2, {255, 255, 255, a});
        if (pulse > 0.7f) {
            fill_r(r, sx - 2, sy, 6, 2, {255, 255, 255, static_cast<std::uint8_t>(a / 2)});
            fill_r(r, sx, sy - 2, 2, 6, {255, 255, 255, static_cast<std::uint8_t>(a / 2)});
        }
    }
}

}  // namespace

const UiTheme &get_theme(ThemeId id) {
    return (id == ThemeId::SoraSky8Bit) ? kSoraSkyTheme : kNightTheme;
}

ThemeId next_theme(ThemeId id) {
    return (id == ThemeId::NightRabbit) ? ThemeId::SoraSky8Bit : ThemeId::NightRabbit;
}

void draw_theme_background(SDL_Renderer *r, const UiTheme &theme, const std::vector<StarPoint> &stars, float time,
                           bool animate) {
    if (theme.id == ThemeId::SoraSky8Bit) {
        draw_pixel_sky_8bit(r, time, animate);
        return;
    }

    for (int y = 0; y < kScreenH; y += 2) {
        const float t = static_cast<float>(y) / static_cast<float>(kScreenH);
        const UiColor c{
            static_cast<std::uint8_t>(theme.bg_top.r + (theme.bg_bottom.r - theme.bg_top.r) * t),
            static_cast<std::uint8_t>(theme.bg_top.g + (theme.bg_bottom.g - theme.bg_top.g) * t),
            static_cast<std::uint8_t>(theme.bg_top.b + (theme.bg_bottom.b - theme.bg_top.b) * t),
            255,
        };
        fill_r(r, 0, y, kScreenW, 2, c);
    }
    if (!animate) return;
    for (const StarPoint &s : stars) {
        const float pulse = 0.45f + 0.55f * (0.5f + 0.5f * std::sin(time * s.speed + s.phase));
        const std::uint8_t alpha = static_cast<std::uint8_t>(pulse * 220.f);
        fill_r(r, static_cast<int>(s.x), static_cast<int>(s.y), s.size, s.size, {220, 234, 255, alpha});
    }
}

void save_ui_prefs(const std::string &data_dir, ThemeId theme, bool animate_bg, bool clock_333) {
    std::ofstream out(data_dir + "/ui.cfg", std::ios::trunc);
    if (!out) return;
    out << "theme=" << static_cast<int>(theme) << '\n';
    out << "animate_bg=" << (animate_bg ? 1 : 0) << '\n';
    out << "clock_333=" << (clock_333 ? 1 : 0) << '\n';
}

void load_ui_prefs(const std::string &data_dir, ThemeId &theme, bool &animate_bg, bool &clock_333) {
    std::ifstream in(data_dir + "/ui.cfg");
    if (!in) return;
    for (std::string line; std::getline(in, line);) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        if (line.rfind("theme=", 0) == 0) {
            const int v = std::atoi(line.c_str() + 6);
            theme = (v == 1) ? ThemeId::SoraSky8Bit : ThemeId::NightRabbit;
        } else if (line.rfind("animate_bg=", 0) == 0) {
            animate_bg = (std::atoi(line.c_str() + 11) != 0);
        } else if (line.rfind("clock_333=", 0) == 0) {
            clock_333 = (std::atoi(line.c_str() + 10) != 0);
        }
    }
}

}  // namespace lr
