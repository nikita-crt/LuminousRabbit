#include "vn_engine.hpp"

#include "font8x8.h"

#include <SDL2/SDL_image.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

namespace lr {
namespace {

constexpr int kScreenW = 480;
constexpr int kScreenH = 272;

enum Opcode : std::uint8_t {
    OP_TEXT = 1,
    OP_HITRET = 2,
    OP_CG = 3,
    OP_CHAR = 4,
    OP_CLEAR_CHAR = 5,
    OP_UPDATE = 6,
    OP_BGM = 7,
    OP_STOP_BGM = 8,
    OP_SE = 9,
    OP_STOP_SE = 10,
    OP_BLACKOUT = 11,
    OP_CHANGE = 12,
    OP_WAIT = 13,
    OP_EYECATCH = 14,
    OP_HIDE = 15,
};

std::string lower_str(std::string s) {
    for (char &c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::uint16_t rd16(const std::uint8_t *p) { return static_cast<std::uint16_t>(p[0] | (p[1] << 8u)); }
std::uint32_t rd32(const std::uint8_t *p) { return rd16(p) | (std::uint32_t{rd16(p + 2)} << 16u); }

void fill(SDL_Renderer *r, int x, int y, int w, int h, std::uint8_t cr, std::uint8_t cg, std::uint8_t cb, std::uint8_t ca) {
    SDL_Rect rect{x, y, w, h};
    SDL_SetRenderDrawColor(r, cr, cg, cb, ca);
    SDL_RenderFillRect(r, &rect);
}

void stroke(SDL_Renderer *r, int x, int y, int w, int h, std::uint8_t cr, std::uint8_t cg, std::uint8_t cb, std::uint8_t ca) {
    SDL_Rect rect{x, y, w, h};
    SDL_SetRenderDrawColor(r, cr, cg, cb, ca);
    SDL_RenderDrawRect(r, &rect);
}

void draw_str(SDL_Renderer *r, int x, int y, const std::string &text, std::uint8_t cr, std::uint8_t cg, std::uint8_t cb) {
    SDL_SetRenderDrawColor(r, cr, cg, cb, 255);
    int cx = x;
    for (unsigned char ch : text) {
        if (ch >= 32 && ch <= 126) {
            const std::uint8_t *glyph = kFont8x8[ch - 32];
            for (int row = 0; row < 8; ++row) {
                const std::uint8_t bits = glyph[row];
                if (!bits) continue;
                for (int col = 0; col < 8; ++col) {
                    if (bits & (0x80u >> col)) {
                        SDL_Rect px{cx + col, y + row, 1, 1};
                        SDL_RenderFillRect(r, &px);
                    }
                }
            }
        }
        cx += 8;
    }
}

bool read_file_bytes(const std::string &path, std::vector<std::uint8_t> &out) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return false;
    const std::streamsize size = in.tellg();
    if (size <= 0) return false;
    out.resize(static_cast<std::size_t>(size));
    in.seekg(0);
    return static_cast<bool>(in.read(reinterpret_cast<char *>(out.data()), size));
}

}  // namespace

std::string to_ascii_safe(const std::string &utf8) {
    std::string out;
    out.reserve(utf8.size());
    for (std::size_t i = 0; i < utf8.size();) {
        const unsigned char c = static_cast<unsigned char>(utf8[i]);
        if (c < 0x80u) {
            out += (c == '\r' || c == '\t') ? ' ' : static_cast<char>(c);
            ++i;
            continue;
        }
        // Decode common UTF-8 punctuation used in English VN scripts.
        std::uint32_t cp = 0;
        std::size_t len = 1;
        if ((c & 0xE0u) == 0xC0u && i + 1 < utf8.size()) {
            cp = ((c & 0x1Fu) << 6) | (static_cast<unsigned char>(utf8[i + 1]) & 0x3Fu);
            len = 2;
        } else if ((c & 0xF0u) == 0xE0u && i + 2 < utf8.size()) {
            cp = ((c & 0x0Fu) << 12) | ((static_cast<unsigned char>(utf8[i + 1]) & 0x3Fu) << 6) |
                 (static_cast<unsigned char>(utf8[i + 2]) & 0x3Fu);
            len = 3;
        } else if ((c & 0xF8u) == 0xF0u && i + 3 < utf8.size()) {
            len = 4;
        }
        switch (cp) {
        case 0x2018u: case 0x2019u: out += '\''; break;
        case 0x201Cu: case 0x201Du: out += '"'; break;
        case 0x2013u: case 0x2014u: out += '-'; break;
        case 0x2026u: out += "..."; break;
        case 0x00A0u: case 0x3000u: out += ' '; break;
        default: out += (cp >= 0x3000u) ? "" : "?"; break;
        }
        i += len;
    }
    return out;
}

std::vector<std::string> wrap_text(const std::string &text, std::size_t max_cols) {
    std::vector<std::string> lines;
    std::string cur;
    std::size_t i = 0;
    while (i < text.size()) {
        while (i < text.size() && text[i] == ' ') ++i;
        if (i >= text.size()) break;
        std::size_t j = i;
        while (j < text.size() && text[j] != ' ' && text[j] != '\n') ++j;
        const std::string word = text.substr(i, j - i);
        if (cur.empty()) {
            cur = word;
        } else if (cur.size() + 1 + word.size() <= max_cols) {
            cur += ' ';
            cur += word;
        } else {
            lines.push_back(cur);
            cur = word;
        }
        i = j;
        if (i < text.size() && text[i] == '\n') {
            lines.push_back(cur);
            cur.clear();
            ++i;
        }
    }
    if (!cur.empty()) lines.push_back(cur);
    return lines;
}

VnEngine::VnEngine(SDL_Renderer *renderer, const std::string &data_dir)
    : renderer_(renderer), data_dir_(data_dir) {
    IMG_Init(IMG_INIT_PNG);
    if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048) == 0) {
        audio_ready_ = true;
        Mix_AllocateChannels(4);
    }
    std::ifstream order(data_dir_ + "/scripts/order.txt");
    for (std::string line; std::getline(order, line);) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' ')) line.pop_back();
        if (!line.empty()) scenarios_.push_back(line);
    }
}

VnEngine::~VnEngine() {
    stop_audio();
    if (bg_texture_ != nullptr) SDL_DestroyTexture(bg_texture_);
    clear_char_textures();
    if (audio_ready_) Mix_CloseAudio();
    IMG_Quit();
}

const std::string &VnEngine::str(std::uint32_t id) const {
    static const std::string kEmpty;
    return id < strings_.size() ? strings_[id] : kEmpty;
}

void VnEngine::clear_char_textures() {
    for (CharSlot &slot : chars_) {
        if (slot.texture != nullptr) SDL_DestroyTexture(slot.texture);
    }
    chars_.clear();
}

void VnEngine::stop_audio() {
    if (bgm_ != nullptr) {
        Mix_HaltMusic();
        Mix_FreeMusic(bgm_);
        bgm_ = nullptr;
        bgm_name_.clear();
    }
    if (se_ != nullptr) {
        Mix_HaltChannel(-1);
        Mix_FreeChunk(se_);
        se_ = nullptr;
    }
    playing_label_.clear();
}

bool VnEngine::is_audio_playing() const {
    if (!audio_ready_) return false;
    return Mix_PlayingMusic() != 0 || Mix_Playing(-1) > 0;
}

bool VnEngine::play_file_bgm(const std::string &full_path, const std::string &label) {
    if (!audio_ready_ || full_path.empty()) return false;
    Mix_Music *next = Mix_LoadMUS(full_path.c_str());
    if (next == nullptr) return false;
    stop_audio();
    bgm_ = next;
    bgm_name_ = label;
    playing_label_ = label;
    Mix_PlayMusic(bgm_, -1);
    return true;
}

bool VnEngine::play_file_se(const std::string &full_path, const std::string &label) {
    if (!audio_ready_ || full_path.empty()) return false;
    Mix_Chunk *chunk = Mix_LoadWAV(full_path.c_str());
    if (chunk == nullptr) return false;
    stop_audio();
    se_ = chunk;
    playing_label_ = label;
    Mix_PlayChannel(-1, se_, 0);
    return true;
}

bool VnEngine::has_save_file() const {
    std::ifstream in(data_dir_ + "/save.dat");
    return static_cast<bool>(in);
}

void VnEngine::set_bg(const std::string &name) {
    if (name.empty()) return;
    const std::string key = lower_str(name);
    if (key == bg_name_ && (bg_texture_ != nullptr || bg_is_solid_)) return;

    // Handle solid-color @Cg directives ("BLACK", "WHITE", or "R,G,B").
    auto set_solid = [&](std::uint8_t r, std::uint8_t g, std::uint8_t b) {
        if (bg_texture_ != nullptr) {
            SDL_DestroyTexture(bg_texture_);
            bg_texture_ = nullptr;
        }
        bg_solid_ = SDL_Color{r, g, b, 255};
        bg_is_solid_ = true;
        bg_name_ = key;
        blackout_ = false;
    };
    if (key == "black") {
        set_solid(0, 0, 0);
        return;
    }
    if (key == "white") {
        set_solid(255, 255, 255);
        return;
    }
    int r = 0, g = 0, b = 0;
    if (std::sscanf(key.c_str(), "%d,%d,%d", &r, &g, &b) == 3) {
        set_solid(static_cast<std::uint8_t>(std::max(0, std::min(255, r))),
                  static_cast<std::uint8_t>(std::max(0, std::min(255, g))),
                  static_cast<std::uint8_t>(std::max(0, std::min(255, b))));
        return;
    }

    const std::string path = data_dir_ + "/bg/" + key + ".png";
    SDL_Surface *surf = IMG_Load(path.c_str());
    if (surf == nullptr) return;
    if (bg_texture_ != nullptr) SDL_DestroyTexture(bg_texture_);
    bg_texture_ = SDL_CreateTextureFromSurface(renderer_, surf);
    SDL_FreeSurface(surf);
    bg_is_solid_ = false;
    bg_name_ = key;
    blackout_ = false;
}

void VnEngine::set_char(const std::string &name, int x, int y, int order) {
    if (name.empty()) return;
    const std::string key = lower_str(name);
    const std::string path = data_dir_ + "/char/" + key + ".png";
    SDL_Surface *surf = IMG_Load(path.c_str());
    if (surf == nullptr) return;
    SDL_Texture *tex = SDL_CreateTextureFromSurface(renderer_, surf);
    const int w = surf->w, h = surf->h;
    SDL_FreeSurface(surf);
    if (tex == nullptr) return;
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);

    // Replace existing sprite with same character prefix (e.g. ca02_*).
    const std::string prefix = key.substr(0, std::min<std::size_t>(4, key.size()));
    for (CharSlot &slot : chars_) {
        if (slot.file.rfind(prefix, 0) == 0) {
            if (slot.texture != nullptr) SDL_DestroyTexture(slot.texture);
            slot = CharSlot{key, tex, x, y, w, h, order};
            std::sort(chars_.begin(), chars_.end(), [](const CharSlot &a, const CharSlot &b) { return a.order < b.order; });
            return;
        }
    }
    chars_.push_back(CharSlot{key, tex, x, y, w, h, order});
    std::sort(chars_.begin(), chars_.end(), [](const CharSlot &a, const CharSlot &b) { return a.order < b.order; });
}

void VnEngine::clear_chars(const std::string &id) {
    if (id.empty()) {
        clear_char_textures();
        return;
    }
    const std::string prefix = lower_str(id).substr(0, std::min<std::size_t>(4, id.size()));
    chars_.erase(std::remove_if(chars_.begin(), chars_.end(), [&](CharSlot &slot) {
        if (slot.file.rfind(prefix, 0) == 0) {
            if (slot.texture != nullptr) SDL_DestroyTexture(slot.texture);
            return true;
        }
        return false;
    }), chars_.end());
}

void VnEngine::play_bgm(const std::string &name, int fade_ms) {
    if (!audio_ready_ || name.empty()) return;
    const std::string key = lower_str(name);
    if (key == bgm_name_ && Mix_PlayingMusic()) return;
    const std::string path = data_dir_ + "/bgm/" + key + ".ogg";
    Mix_Music *next = Mix_LoadMUS(path.c_str());
    if (next == nullptr) return;
    if (bgm_ != nullptr) {
        Mix_HaltMusic();
        Mix_FreeMusic(bgm_);
    }
    bgm_ = next;
    bgm_name_ = key;
    if (fade_ms > 0) Mix_FadeInMusic(bgm_, -1, fade_ms);
    else Mix_PlayMusic(bgm_, -1);
}

void VnEngine::stop_bgm(int fade_ms) {
    if (!audio_ready_ || bgm_ == nullptr) return;
    if (fade_ms > 0) Mix_FadeOutMusic(fade_ms);
    else Mix_HaltMusic();
    bgm_name_.clear();
}

void VnEngine::play_se(const std::string &name) {
    if (!audio_ready_ || name.empty()) return;
    const std::string path = data_dir_ + "/se/" + lower_str(name) + ".ogg";
    Mix_Chunk *chunk = Mix_LoadWAV(path.c_str());
    if (chunk == nullptr) return;
    if (se_ != nullptr) {
        Mix_HaltChannel(-1);
        Mix_FreeChunk(se_);
    }
    se_ = chunk;
    Mix_PlayChannel(-1, se_, 0);
}

bool VnEngine::load_scenario(const std::string &stem, std::size_t start_pc) {
    std::vector<std::uint8_t> bytes;
    const std::string path = data_dir_ + "/scripts/" + stem + ".lrvn";
    if (!read_file_bytes(path, bytes) || bytes.size() < 16u) return false;
    if (std::memcmp(bytes.data(), "LRVN", 4) != 0 || rd32(bytes.data() + 4) != 1u) return false;

    const std::uint32_t op_count = rd32(bytes.data() + 8);
    std::size_t pos = 16u;
    std::vector<Instruction> new_ops;
    new_ops.reserve(op_count);
    for (std::uint32_t i = 0; i < op_count; ++i) {
        if (pos + 4u > bytes.size()) return false;
        Instruction ins;
        ins.opcode = bytes[pos];
        const std::uint8_t argc = bytes[pos + 1];
        pos += 4u;
        if (pos + argc * 4u > bytes.size()) return false;
        ins.args.reserve(argc);
        for (std::uint8_t a = 0; a < argc; ++a) {
            ins.args.push_back(rd32(bytes.data() + pos));
            pos += 4u;
        }
        new_ops.push_back(std::move(ins));
    }
    if (pos + 4u > bytes.size()) return false;
    const std::uint32_t str_count = rd32(bytes.data() + pos);
    pos += 4u;
    std::vector<std::string> new_strings;
    new_strings.reserve(str_count);
    for (std::uint32_t i = 0; i < str_count; ++i) {
        if (pos + 2u > bytes.size()) return false;
        const std::uint16_t len = rd16(bytes.data() + pos);
        pos += 2u;
        if (pos + len > bytes.size()) return false;
        new_strings.emplace_back(reinterpret_cast<const char *>(bytes.data() + pos), len);
        pos += len;
    }

    current_scenario_ = stem;
    ops_ = std::move(new_ops);
    strings_ = std::move(new_strings);
    pc_ = std::min(start_pc, ops_.size());
    speaker_.clear();
    line_.clear();
    waiting_ = false;
    ended_ = false;
    ui_hidden_ = false;
    blackout_ = false;
    if (start_pc == 0) clear_char_textures();
    run_until_pause();
    return true;
}

bool VnEngine::start(bool resume) {
    if (scenarios_.empty()) return false;
    if (resume) {
        SaveState saved;
        if (load_progress(saved) && !saved.scenario.empty()) {
            // Replay visual/audio state briefly? Start right at saved scenario pc=0 if missing context,
            // or seek forward rebuilding latest BG/BGM/char before saved.pc.
            if (load_scenario(saved.scenario, 0)) {
                while (pc_ < saved.pc && pc_ < ops_.size()) {
                    const Instruction &ins = ops_[pc_++];
                    if (ins.opcode == OP_CG && !ins.args.empty()) set_bg(str(ins.args[0]));
                    else if (ins.opcode == OP_CHAR && ins.args.size() >= 4)
                        set_char(str(ins.args[0]), std::atoi(str(ins.args[1]).c_str()), std::atoi(str(ins.args[2]).c_str()),
                                 std::atoi(str(ins.args[3]).c_str()));
                    else if (ins.opcode == OP_CLEAR_CHAR) clear_chars(ins.args.empty() ? "" : str(ins.args[0]));
                    else if (ins.opcode == OP_BGM && !ins.args.empty()) play_bgm(str(ins.args[0]), 0);
                    else if (ins.opcode == OP_STOP_BGM) stop_bgm(0);
                    else if (ins.opcode == OP_BLACKOUT) blackout_ = true;
                }
                waiting_ = false;
                run_until_pause();
                return true;
            }
        }
    }
    return load_scenario(scenarios_.front(), 0);
}

void VnEngine::run_until_pause() {
    while (pc_ < ops_.size() && !waiting_) {
        const Instruction &ins = ops_[pc_++];
        switch (ins.opcode) {
        case OP_TEXT:
            if (ins.args.size() >= 3) {
                speaker_ = to_ascii_safe(str(ins.args[0]));
                line_ = to_ascii_safe(str(ins.args[2]));
                waiting_ = true;
            }
            break;
        case OP_CG:
            if (!ins.args.empty()) set_bg(str(ins.args[0]));
            break;
        case OP_CHAR:
            if (ins.args.size() >= 4)
                set_char(str(ins.args[0]), std::atoi(str(ins.args[1]).c_str()), std::atoi(str(ins.args[2]).c_str()),
                         std::atoi(str(ins.args[3]).c_str()));
            break;
        case OP_CLEAR_CHAR:
            clear_chars(ins.args.empty() ? "" : str(ins.args[0]));
            break;
        case OP_BGM:
            if (!ins.args.empty()) play_bgm(str(ins.args[0]), ins.args.size() >= 2 ? std::atoi(str(ins.args[1]).c_str()) : 0);
            break;
        case OP_STOP_BGM:
            stop_bgm(ins.args.empty() ? 0 : std::atoi(str(ins.args[0]).c_str()));
            break;
        case OP_SE:
            if (!ins.args.empty()) play_se(str(ins.args[0]));
            break;
        case OP_STOP_SE:
            if (audio_ready_) Mix_HaltChannel(-1);
            break;
        case OP_BLACKOUT:
            blackout_ = true;
            clear_char_textures();
            break;
        case OP_CHANGE:
            if (!ins.args.empty()) {
                const std::string target = str(ins.args[0]);
                if (!target.empty() && load_scenario(target, 0)) {
                    save_progress();
                    return;
                }
            }
            break;
        case OP_HIDE:
            speaker_.clear();
            line_.clear();
            break;
        default:
            break;
        }
    }
    if (pc_ >= ops_.size() && !waiting_) ended_ = true;
}

void VnEngine::advance() {
    if (ui_hidden_) {
        ui_hidden_ = false;
        return;
    }
    if (ended_) {
        step_scenario(1);
        return;
    }
    waiting_ = false;
    run_until_pause();
    save_progress();
}

void VnEngine::step_scenario(int delta) {
    if (scenarios_.empty()) return;
    int idx = 0;
    for (std::size_t i = 0; i < scenarios_.size(); ++i) {
        if (scenarios_[i] == current_scenario_) {
            idx = static_cast<int>(i);
            break;
        }
    }
    idx = (idx + delta + static_cast<int>(scenarios_.size())) % static_cast<int>(scenarios_.size());
    load_scenario(scenarios_[static_cast<std::size_t>(idx)], 0);
    save_progress();
}

void VnEngine::render(float elapsed) {
    if (!blackout_ && bg_texture_ != nullptr && !bg_is_solid_) {
        fill(renderer_, 0, 0, kScreenW, kScreenH, 0, 0, 0, 255);
        SDL_Rect full{0, 0, kScreenW, kScreenH};
        SDL_RenderCopy(renderer_, bg_texture_, nullptr, &full);
    } else if (!blackout_ && bg_is_solid_) {
        fill(renderer_, 0, 0, kScreenW, kScreenH, bg_solid_.r, bg_solid_.g, bg_solid_.b, 255);
    } else {
        fill(renderer_, 0, 0, kScreenW, kScreenH, 0, 0, 0, 255);
    }
    if (!blackout_) {
        for (const CharSlot &slot : chars_) {
            if (slot.texture == nullptr) continue;
            // KiriKiri stage coordinates center around x=0 in an 800x600 viewport.
            const int cx = kScreenW / 2 + slot.x * kScreenW / 800;
            const int dst_y = kScreenH - slot.h + slot.y * kScreenH / 600;
            SDL_Rect dst{cx - slot.w / 2, dst_y, slot.w, slot.h};
            SDL_RenderCopy(renderer_, slot.texture, nullptr, &dst);
        }
    }
    if (ui_hidden_) return;

    // Dialogue box
    const int bx = 10, by = 182, bw = 460, bh = 80;
    fill(renderer_, bx, by, bw, bh, 12, 16, 36, 215);
    stroke(renderer_, bx, by, bw, bh, 120, 198, 255, 220);

    if (!speaker_.empty()) {
        const int nw = std::max(84, static_cast<int>(speaker_.size()) * 8 + 20);
        fill(renderer_, bx, by - 18, nw, 18, 20, 28, 60, 235);
        stroke(renderer_, bx, by - 18, nw, 18, 255, 224, 130, 230);
        draw_str(renderer_, bx + 10, by - 13, speaker_, 255, 224, 130);
    }

    if (ended_) {
        draw_str(renderer_, bx + 14, by + 16, "End of converted scenario.", 242, 245, 255);
        draw_str(renderer_, bx + 14, by + 34, "Press X for next, or O for launcher.", 166, 178, 212);
    } else {
        const auto lines = wrap_text(line_, 53);
        const int max_lines = 5;
        for (int i = 0; i < static_cast<int>(lines.size()) && i < max_lines; ++i) {
            draw_str(renderer_, bx + 14, by + 12 + i * 13, lines[static_cast<std::size_t>(i)], 242, 245, 255);
        }
    }

    // Small blinking advance prompt
    if (waiting_ && std::sin(elapsed * 6.0f) > -0.1f) {
        fill(renderer_, bx + bw - 16, by + bh - 14, 7, 7, 255, 224, 130, 255);
    }

    // Subtle top-right scenario indicator
    fill(renderer_, kScreenW - 86, 4, 82, 14, 8, 12, 28, 170);
    draw_str(renderer_, kScreenW - 82, 7, current_scenario_, 166, 178, 212);
}

void VnEngine::save_progress() const {
    if (current_scenario_.empty()) return;
    std::ofstream out(data_dir_ + "/save.dat", std::ios::trunc);
    if (out) out << current_scenario_ << '\n' << pc_ << '\n';
}

bool VnEngine::load_progress(SaveState &out) const {
    std::ifstream in(data_dir_ + "/save.dat");
    if (!in) return false;
    std::getline(in, out.scenario);
    while (!out.scenario.empty() && (out.scenario.back() == '\r' || out.scenario.back() == '\n')) out.scenario.pop_back();
    in >> out.pc;
    return !out.scenario.empty();
}

}  // namespace lr
