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

enum class BoxColorId {
    ThemeAuto = 0,
    IvoryLace = 1,
    Midnight = 2,
    SakuraRose = 3,
    Hydrangea = 4,
    SkyGlass = 5,
    BlackRibbon = 6,
    Count = 7,
};

enum class BoxSizeId {
    Compact = 0,
    Normal = 1,
    Large = 2,
    Count = 3,
};

struct TextBoxPrefs {
    int opacity_pct{85};  // 25, 45, 65, 85, 100
    BoxColorId color{BoxColorId::ThemeAuto};
    BoxSizeId size{BoxSizeId::Normal};
};

struct TextBoxPalette {
    UiColor bg;
    UiColor outer;
    UiColor inner;
    UiColor text;
    UiColor speaker_bg;
    UiColor speaker_text;
    UiColor accent;
    UiColor ribbon;
    bool dark_bg;
};

const UiTheme &get_theme(ThemeId id);
ThemeId next_theme(ThemeId id);

const char *box_color_name(BoxColorId id);
const char *box_size_name(BoxSizeId id);
int step_box_opacity(int current, int delta);
BoxColorId step_box_color(BoxColorId current, int delta);
BoxSizeId step_box_size(BoxSizeId current, int delta);
TextBoxPalette resolve_textbox_palette(const UiTheme &theme, const TextBoxPrefs &prefs);

void draw_theme_background(SDL_Renderer *r, const UiTheme &theme, const std::vector<StarPoint> &stars, float time,
                           bool animate);

void save_ui_prefs(const std::string &data_dir, ThemeId theme, bool animate_bg, bool clock_333,
                   const TextBoxPrefs &box);
void load_ui_prefs(const std::string &data_dir, ThemeId &theme, bool &animate_bg, bool &clock_333,
                   TextBoxPrefs &box);

}  // namespace lr
