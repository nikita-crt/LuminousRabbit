#pragma once
// Compact LRVN visual novel runtime for Luminous Rabbit (PSP 480x272 & host preview).
// Supports smooth BG/CG crossfades, sprite fade-ins, @Flash overlays, @if/@elsif/@else
// branching with flags, interactive @AddSelect/@StartSelect choices, and a dialogue backlog.
// Loads assets strictly from the user's local data/ directory.

#include "theme.hpp"

#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>

#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace lr {

struct Instruction {
    std::uint8_t opcode{};
    std::vector<std::uint32_t> args;
};

struct CharSlot {
    std::string file;
    SDL_Texture *texture{};
    int x{};  // center X in 800x600 space
    int y{};  // offset Y in 800x600 space
    int w{};
    int h{};
    int order{};
    float fade_start{-1.f};
};

struct ChoiceItem {
    std::string text;
    std::string hint;
};

struct BacklogEntry {
    std::string speaker;
    std::string line;
};

struct SaveState {
    std::string scenario;
    std::size_t pc{};
    std::string timestamp;
    std::string speaker;
    std::string snippet;
    std::vector<int> flags;
};

constexpr int kSaveSlotCount = 36;

class VnEngine {
public:
    VnEngine(SDL_Renderer *renderer, const std::string &data_dir);
    ~VnEngine();

    [[nodiscard]] bool has_data() const { return !scenarios_.empty(); }
    [[nodiscard]] const std::string &data_dir() const { return data_dir_; }
    [[nodiscard]] std::size_t scenario_count() const { return scenarios_.size(); }
    [[nodiscard]] const std::string &current_scenario() const { return current_scenario_; }
    [[nodiscard]] bool audio_ready() const { return audio_ready_; }

    [[nodiscard]] bool choosing() const { return choosing_; }
    [[nodiscard]] bool backlog_open() const { return backlog_open_; }
    [[nodiscard]] std::size_t backlog_size() const { return backlog_.size(); }
    [[nodiscard]] bool light_theme() const { return light_theme_; }
    void set_light_theme(bool light) { light_theme_ = light; }
    void set_textbox_prefs(const TextBoxPrefs &prefs) { textbox_prefs_ = prefs; }
    void set_theme(const UiTheme *theme) {
        active_theme_ = theme;
        if (theme != nullptr) light_theme_ = theme->light_ui;
    }

    bool start(bool resume = true);
    bool load_scenario(const std::string &stem, std::size_t start_pc = 0);
    bool play_file_bgm(const std::string &full_path, const std::string &label);
    bool play_file_se(const std::string &full_path, const std::string &label);
    void stop_audio();
    [[nodiscard]] bool is_audio_playing() const;
    [[nodiscard]] const std::string &playing_label() const { return playing_label_; }
    [[nodiscard]] bool has_save_file() const;

    void advance();
    void move_choice(int delta);
    void toggle_backlog();
    void scroll_backlog(int delta);
    void toggle_auto_mode() { auto_mode_ = !auto_mode_; }
    [[nodiscard]] bool auto_mode() const { return auto_mode_; }
    void toggle_ui() { ui_hidden_ = !ui_hidden_; }
    void step_scenario(int delta);
    void render(float elapsed);

    void save_progress() const;
    [[nodiscard]] bool load_progress(SaveState &out) const;

    bool save_slot(int slot) const;
    bool load_slot(int slot);
    [[nodiscard]] bool read_slot_meta(int slot, SaveState &out) const;
    bool delete_slot(int slot) const;
    [[nodiscard]] bool has_any_slot() const;

private:
    const std::string &str(std::uint32_t id) const;
    std::string resolve_scenario_name(const std::string &name) const;
    bool eval_condition(const std::string &expr) const;
    void push_backlog(const std::string &speaker, const std::string &line);
    void run_until_pause();
    void set_bg(const std::string &name, bool allow_fade = true);
    void set_char(const std::string &name, int x, int y, int order, bool allow_fade = true);
    void clear_chars(const std::string &id);
    void trigger_flash(const std::string &color_str, int duration_ms);
    void play_bgm(const std::string &name, int fade_ms);
    void stop_bgm(int fade_ms);
    void play_se(const std::string &name);
    void clear_char_textures();
    void clear_prev_bg();
    void save_global_flags() const;
    void load_global_flags();

    void render_choices(float elapsed) const;
    void render_backlog() const;

    SDL_Renderer *renderer_{};
    std::string data_dir_;
    std::vector<std::string> scenarios_;
    std::string current_scenario_;
    std::vector<Instruction> ops_;
    std::vector<std::string> strings_;
    std::size_t pc_{};

    std::string speaker_;
    std::string line_;
    bool waiting_{};
    bool blackout_{};
    bool ui_hidden_{};
    bool ended_{};
    bool light_theme_{};
    TextBoxPrefs textbox_prefs_{};
    const UiTheme *active_theme_{};

    // Choice & branching state
    std::vector<ChoiceItem> pending_choices_;
    bool choosing_{};
    int choice_sel_{};
    int last_select_{};
    std::set<int> flags_;
    std::set<int> global_flags_;

    // Backlog viewer state
    std::vector<BacklogEntry> backlog_;
    bool backlog_open_{};
    int backlog_scroll_{};

    // Current & transitioning background
    SDL_Texture *bg_texture_{};
    SDL_Color bg_solid_{0, 0, 0, 255};
    bool bg_is_solid_{true};
    std::string bg_name_;

    SDL_Texture *prev_bg_texture_{};
    SDL_Color prev_bg_solid_{0, 0, 0, 255};
    bool prev_bg_is_solid_{true};
    float bg_fade_start_{-1.f};
    float bg_fade_dur_{0.38f};
    bool bg_fade_active_{};

    // Flash effect
    SDL_Color flash_color_{255, 255, 255, 255};
    float flash_start_{-1.f};
    float flash_dur_{0.35f};
    bool flash_active_{};

    float last_elapsed_{};
    float line_start_elapsed_{-1.f};
    float line_done_elapsed_{-1.f};
    bool line_fully_shown_{true};
    bool auto_mode_{};
    std::vector<CharSlot> chars_;

    bool audio_ready_{};
    Mix_Music *bgm_{};
    std::string bgm_name_;
    Mix_Chunk *se_{};
    std::string playing_label_;
};

// Shared styled VN dialogue box helper (used by both gameplay and Settings live preview).
void draw_styled_textbox(SDL_Renderer *r, const UiTheme &theme, const TextBoxPrefs &prefs,
                         const std::string &speaker, const std::string &text, float elapsed,
                         bool show_advance_prompt = true, bool is_end_msg = false,
                         std::size_t visible_chars = static_cast<std::size_t>(-1));

// Shared bitmap text helper (defined in vn_engine.cpp).
std::string to_ascii_safe(const std::string &utf8);
std::vector<std::string> wrap_text(const std::string &text, std::size_t max_cols);

}  // namespace lr
