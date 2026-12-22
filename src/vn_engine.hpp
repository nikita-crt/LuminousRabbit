#pragma once
// Compact LRVN visual novel runtime for Luminous Rabbit (PSP 480x272 & host preview).
// Loads compiled .lrvn scripts, resized PNG backgrounds/sprites, and Ogg Vorbis audio
// strictly from the user's local data/ directory.

#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>

#include <cstdint>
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
};

struct SaveState {
    std::string scenario;
    std::size_t pc{};
};

class VnEngine {
public:
    VnEngine(SDL_Renderer *renderer, const std::string &data_dir);
    ~VnEngine();

    [[nodiscard]] bool has_data() const { return !scenarios_.empty(); }
    [[nodiscard]] const std::string &data_dir() const { return data_dir_; }
    [[nodiscard]] std::size_t scenario_count() const { return scenarios_.size(); }
    [[nodiscard]] const std::string &current_scenario() const { return current_scenario_; }
    [[nodiscard]] bool audio_ready() const { return audio_ready_; }

    bool start(bool resume = true);
    bool load_scenario(const std::string &stem, std::size_t start_pc = 0);
    bool play_file_bgm(const std::string &full_path, const std::string &label);
    bool play_file_se(const std::string &full_path, const std::string &label);
    void stop_audio();
    [[nodiscard]] bool is_audio_playing() const;
    [[nodiscard]] const std::string &playing_label() const { return playing_label_; }
    [[nodiscard]] bool has_save_file() const;

    void advance();
    void toggle_ui() { ui_hidden_ = !ui_hidden_; }
    void step_scenario(int delta);
    void render(float elapsed);

    void save_progress() const;
    [[nodiscard]] bool load_progress(SaveState &out) const;

private:
    const std::string &str(std::uint32_t id) const;
    void run_until_pause();
    void set_bg(const std::string &name);
    void set_char(const std::string &name, int x, int y, int order);
    void clear_chars(const std::string &id);
    void play_bgm(const std::string &name, int fade_ms);
    void stop_bgm(int fade_ms);
    void play_se(const std::string &name);
    void clear_char_textures();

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

    SDL_Texture *bg_texture_{};
    SDL_Color bg_solid_{0, 0, 0, 255};
    bool bg_is_solid_{true};
    std::string bg_name_;
    std::vector<CharSlot> chars_;

    bool audio_ready_{};
    Mix_Music *bgm_{};
    std::string bgm_name_;
    Mix_Chunk *se_{};
    std::string playing_label_;
};

// Shared bitmap text helper (defined in main.cpp / vn_engine.cpp).
std::string to_ascii_safe(const std::string &utf8);
std::vector<std::string> wrap_text(const std::string &text, std::size_t max_cols);

}  // namespace lr
