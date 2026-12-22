#pragma once
// UI appearance themes for Luminous Rabbit (PSP 480x272 & host).
// Smooth late-2000s anime VN / lolita summer elegance. Zero copyrighted assets bundled.

#include "soft_ui.hpp"

#include <SDL2/SDL.h>

#include <cstdint>
#include <string>
#include <vector>

namespace lr {

using UiColor = Rgba;

enum class ThemeId {
    NightRabbit = 0,  // Twilight Lace
    SoraSky8Bit = 1,  // Sora Summer
};

struct StarPoint {
    float x, y, phase, speed;
    std::uint8_t size;
};

struct UiTheme {
    ThemeId id;
    const char *name;
    const char *short_desc;
    bool light_ui;

    UiColor bg_top;
    UiColor bg_bottom;
    UiColor title_text;
    UiColor title_shadow;
    UiColor text;
    UiColor muted;
    UiColor accent;
    UiColor lavender;
    UiColor gold;
    UiColor mint;
    UiColor warn;
    UiColor warn_bg;

    UiColor panel_bg;
    UiColor panel_inner;
    UiColor panel_shadow;
    UiColor btn_bg;
    UiColor btn_sel_bg;
    UiColor btn_stripe_idle;
    UiColor btn_border_idle;
    UiColor list_sel_bg;
    UiColor divider;
    UiColor pearl;
    UiColor preview_bg;
    UiColor footer_bg;
    UiColor footer_text;
    UiColor footer_ver;
    UiColor logo_card_bg;
    UiColor logo_card_border;
    UiColor ribbon_wing;
    UiColor ribbon_center;
};

const UiTheme &get_theme(ThemeId id);
ThemeId next_theme(ThemeId id);

void draw_theme_background(SDL_Renderer *r, const UiTheme &theme, const std::vector<StarPoint> &stars, float time,
                           bool animate);

void save_ui_prefs(const std::string &data_dir, ThemeId theme, bool animate_bg, bool clock_333);
void load_ui_prefs(const std::string &data_dir, ThemeId &theme, bool &animate_bg, bool &clock_333);

}  // namespace lr
