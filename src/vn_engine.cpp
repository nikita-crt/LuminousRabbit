#include "vn_engine.hpp"

#include "soft_ui.hpp"

#include <SDL2/SDL_image.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>

namespace lr {
namespace {

constexpr int kScreenW = 480;
constexpr int kScreenH = 272;
constexpr std::size_t kMaxBacklog = 40;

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
    OP_ADD_SELECT = 16,
    OP_START_SELECT = 17,
    OP_ON_FLAG = 18,
    OP_ON_GLOBAL_FLAG = 19,
    OP_IF = 20,
    OP_JUMP = 21,
    OP_FLASH = 22,
};

std::string lower_str(std::string s) {
    for (char &c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::uint16_t rd16(const std::uint8_t *p) { return static_cast<std::uint16_t>(p[0] | (p[1] << 8u)); }
std::uint32_t rd32(const std::uint8_t *p) { return rd16(p) | (std::uint32_t{rd16(p + 2)} << 16u); }

void fill(SDL_Renderer *r, int x, int y, int w, int h, std::uint8_t cr, std::uint8_t cg, std::uint8_t cb,
          std::uint8_t ca) {
    SDL_Rect rect{x, y, w, h};
    SDL_SetRenderDrawColor(r, cr, cg, cb, ca);
    SDL_RenderFillRect(r, &rect);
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

bool parse_color_name(const std::string &name, SDL_Color &out) {
    const std::string key = lower_str(name);
    if (key == "black") {
        out = SDL_Color{0, 0, 0, 255};
        return true;
    }
    if (key == "white") {
        out = SDL_Color{255, 255, 255, 255};
        return true;
    }
    int r = 0, g = 0, b = 0;
    if (std::sscanf(key.c_str(), "%d,%d,%d", &r, &g, &b) == 3) {
        out = SDL_Color{static_cast<std::uint8_t>(std::max(0, std::min(255, r))),
                        static_cast<std::uint8_t>(std::max(0, std::min(255, g))),
                        static_cast<std::uint8_t>(std::max(0, std::min(255, b))), 255};
        return true;
    }
    return false;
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
    load_global_flags();
}

VnEngine::~VnEngine() {
    stop_audio();
    clear_prev_bg();
    if (bg_texture_ != nullptr) SDL_DestroyTexture(bg_texture_);
    clear_char_textures();
    if (audio_ready_) Mix_CloseAudio();
    IMG_Quit();
}

const std::string &VnEngine::str(std::uint32_t id) const {
    static const std::string kEmpty;
    return id < strings_.size() ? strings_[id] : kEmpty;
}

std::string VnEngine::resolve_scenario_name(const std::string &name) const {
    const std::string key = lower_str(name);
    for (const std::string &s : scenarios_) {
        if (lower_str(s) == key) return s;
    }
    return name;
}

bool VnEngine::eval_condition(const std::string &raw_expr) const {
    std::string expr = raw_expr;
    bool negate = false;
    while (!expr.empty() && std::isspace(static_cast<unsigned char>(expr.front()))) expr.erase(expr.begin());
    while (!expr.empty() && std::isspace(static_cast<unsigned char>(expr.back()))) expr.pop_back();
    if (!expr.empty() && expr.front() == '!') {
        negate = true;
        expr.erase(expr.begin());
    }

    bool res = false;
    const std::string low = lower_str(expr);
    if (low.find("isrecollect") != std::string::npos) {
        res = false;
    } else if (low.find("chkglobalflagon") != std::string::npos) {
        const std::size_t lp = low.find('(');
        const int id = (lp != std::string::npos) ? std::atoi(low.c_str() + lp + 1) : 0;
        res = global_flags_.count(id) > 0;
    } else if (low.find("chkflagon") != std::string::npos) {
        const std::size_t lp = low.find('(');
        const int id = (lp != std::string::npos) ? std::atoi(low.c_str() + lp + 1) : 0;
        res = flags_.count(id) > 0;
    } else if (low.find("chkselect") != std::string::npos) {
        const std::size_t lp = low.find('(');
        const int id = (lp != std::string::npos) ? std::atoi(low.c_str() + lp + 1) : 0;
        res = (last_select_ == id);
    }
    return negate ? !res : res;
}

void VnEngine::push_backlog(const std::string &speaker, const std::string &line) {
    if (line.empty()) return;
    if (!backlog_.empty() && backlog_.back().speaker == speaker && backlog_.back().line == line) return;
    backlog_.push_back(BacklogEntry{speaker, line});
    if (backlog_.size() > kMaxBacklog) {
        backlog_.erase(backlog_.begin());
    }
}

void VnEngine::clear_char_textures() {
    for (CharSlot &slot : chars_) {
        if (slot.texture != nullptr) SDL_DestroyTexture(slot.texture);
    }
    chars_.clear();
}

void VnEngine::clear_prev_bg() {
    if (prev_bg_texture_ != nullptr) {
        SDL_DestroyTexture(prev_bg_texture_);
        prev_bg_texture_ = nullptr;
    }
    bg_fade_active_ = false;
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

void VnEngine::trigger_flash(const std::string &color_str, int duration_ms) {
    if (!textbox_prefs_.screen_effects) return;
    SDL_Color col{255, 255, 255, 255};
    parse_color_name(color_str, col);
    flash_color_ = col;
    const float mul = effects_speed_mul(textbox_prefs_.effects_speed);
    flash_dur_ = std::max(0.10f, std::min(2.0f, static_cast<float>(duration_ms) / 1000.f * mul));
    flash_start_ = last_elapsed_;
    flash_active_ = true;
}

void VnEngine::set_bg(const std::string &name, bool allow_fade) {
    if (name.empty()) return;
    const std::string key = lower_str(name);
    if (key == bg_name_ && (bg_texture_ != nullptr || bg_is_solid_)) return;

    auto start_bg_fade = [&]() {
        if (!allow_fade || !textbox_prefs_.screen_effects) {
            clear_prev_bg();
            return;
        }
        if (prev_bg_texture_ != nullptr) SDL_DestroyTexture(prev_bg_texture_);
        prev_bg_texture_ = bg_texture_;
        prev_bg_solid_ = bg_solid_;
        prev_bg_is_solid_ = bg_is_solid_;
        bg_texture_ = nullptr;
        bg_fade_start_ = last_elapsed_;
        bg_fade_dur_ = 0.38f * effects_speed_mul(textbox_prefs_.effects_speed);
        bg_fade_active_ = true;
    };

    SDL_Color solid{};
    if (parse_color_name(key, solid)) {
        start_bg_fade();
        bg_solid_ = solid;
        bg_is_solid_ = true;
        bg_name_ = key;
        blackout_ = false;
        return;
    }

    const std::string path = data_dir_ + "/bg/" + key + ".png";
    SDL_Surface *surf = IMG_Load(path.c_str());
    if (surf == nullptr) return;
    SDL_Texture *next_tex = SDL_CreateTextureFromSurface(renderer_, surf);
    SDL_FreeSurface(surf);
    if (next_tex == nullptr) return;
    SDL_SetTextureBlendMode(next_tex, SDL_BLENDMODE_BLEND);

    start_bg_fade();
    bg_texture_ = next_tex;
    bg_is_solid_ = false;
    bg_name_ = key;
    blackout_ = false;
}

void VnEngine::set_char(const std::string &name, int x, int y, int order, bool allow_fade) {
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

    const float fade_t = (allow_fade && textbox_prefs_.screen_effects) ? last_elapsed_ : -1.f;
    const std::string prefix = key.substr(0, std::min<std::size_t>(4, key.size()));
    for (CharSlot &slot : chars_) {
        if (slot.file.rfind(prefix, 0) == 0) {
            if (slot.texture != nullptr) SDL_DestroyTexture(slot.texture);
            slot = CharSlot{key, tex, x, y, w, h, order, fade_t};
            std::sort(chars_.begin(), chars_.end(),
                      [](const CharSlot &a, const CharSlot &b) { return a.order < b.order; });
            return;
        }
    }
    chars_.push_back(CharSlot{key, tex, x, y, w, h, order, fade_t});
    std::sort(chars_.begin(), chars_.end(), [](const CharSlot &a, const CharSlot &b) { return a.order < b.order; });
}

void VnEngine::clear_chars(const std::string &id) {
    if (id.empty()) {
        clear_char_textures();
        return;
    }
    const std::string prefix = lower_str(id).substr(0, std::min<std::size_t>(4, id.size()));
    chars_.erase(std::remove_if(chars_.begin(), chars_.end(),
                                [&](CharSlot &slot) {
                                    if (slot.file.rfind(prefix, 0) == 0) {
                                        if (slot.texture != nullptr) SDL_DestroyTexture(slot.texture);
                                        return true;
                                    }
                                    return false;
                                }),
                 chars_.end());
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
    const std::string resolved = resolve_scenario_name(stem);
    std::vector<std::uint8_t> bytes;
    const std::string path = data_dir_ + "/scripts/" + resolved + ".lrvn";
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

    current_scenario_ = resolved;
    ops_ = std::move(new_ops);
    strings_ = std::move(new_strings);
    pc_ = std::min(start_pc, ops_.size());
    speaker_.clear();
    line_.clear();
    pending_choices_.clear();
    choosing_ = false;
    choice_sel_ = 0;
    backlog_open_ = false;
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
            // Also restore any persisted local flags.
            flags_.clear();
            {
                std::ifstream in(data_dir_ + "/save.dat");
                std::string dummy;
                std::size_t dummy_pc = 0;
                std::getline(in, dummy);
                in >> dummy_pc;
                std::string tag;
                int fid = 0;
                while (in >> tag >> fid) {
                    if (tag == "F") flags_.insert(fid);
                }
            }
            if (load_scenario(saved.scenario, 0)) {
                while (pc_ < saved.pc && pc_ < ops_.size()) {
                    const Instruction &ins = ops_[pc_++];
                    if (ins.opcode == OP_CG && !ins.args.empty()) set_bg(str(ins.args[0]), false);
                    else if (ins.opcode == OP_CHAR && ins.args.size() >= 4)
                        set_char(str(ins.args[0]), std::atoi(str(ins.args[1]).c_str()),
                                 std::atoi(str(ins.args[2]).c_str()), std::atoi(str(ins.args[3]).c_str()), false);
                    else if (ins.opcode == OP_CLEAR_CHAR) clear_chars(ins.args.empty() ? "" : str(ins.args[0]));
                    else if (ins.opcode == OP_BGM && !ins.args.empty()) play_bgm(str(ins.args[0]), 0);
                    else if (ins.opcode == OP_STOP_BGM) stop_bgm(0);
                    else if (ins.opcode == OP_BLACKOUT) blackout_ = true;
                    else if (ins.opcode == OP_ON_FLAG && !ins.args.empty()) flags_.insert(std::atoi(str(ins.args[0]).c_str()));
                    else if (ins.opcode == OP_ON_GLOBAL_FLAG && !ins.args.empty())
                        global_flags_.insert(std::atoi(str(ins.args[0]).c_str()));
                }
                waiting_ = false;
                run_until_pause();
                return true;
            }
        }
    }
    // Start at the real prologue (00_z000) when available so flags & choices work from the beginning.
    const std::string prologue = resolve_scenario_name("00_z000");
    if (std::find(scenarios_.begin(), scenarios_.end(), prologue) != scenarios_.end()) {
        return load_scenario(prologue, 0);
    }
    return load_scenario(scenarios_.front(), 0);
}

void VnEngine::run_until_pause() {
    while (pc_ < ops_.size() && !waiting_ && !choosing_) {
        const Instruction &ins = ops_[pc_++];
        switch (ins.opcode) {
        case OP_TEXT:
            if (ins.args.size() >= 3) {
                speaker_ = to_ascii_safe(str(ins.args[0]));
                line_ = to_ascii_safe(str(ins.args[2]));
                push_backlog(speaker_, line_);
                line_start_elapsed_ = last_elapsed_;
                line_done_elapsed_ = -1.f;
                line_fully_shown_ = (text_speed_cps(textbox_prefs_.text_speed) <= 0.f);
                waiting_ = true;
            }
            break;
        case OP_CG:
            if (!ins.args.empty()) set_bg(str(ins.args[0]), true);
            break;
        case OP_CHAR:
            if (ins.args.size() >= 4)
                set_char(str(ins.args[0]), std::atoi(str(ins.args[1]).c_str()), std::atoi(str(ins.args[2]).c_str()),
                         std::atoi(str(ins.args[3]).c_str()), true);
            break;
        case OP_CLEAR_CHAR:
            clear_chars(ins.args.empty() ? "" : str(ins.args[0]));
            break;
        case OP_BGM:
            if (!ins.args.empty())
                play_bgm(str(ins.args[0]), ins.args.size() >= 2 ? std::atoi(str(ins.args[1]).c_str()) : 0);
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
            set_bg("black", true);
            clear_char_textures();
            break;
        case OP_FLASH:
            if (!ins.args.empty()) {
                const int ms = ins.args.size() >= 2 ? std::atoi(str(ins.args[1]).c_str()) : 300;
                trigger_flash(str(ins.args[0]), ms);
            }
            break;
        case OP_ADD_SELECT:
            if (!ins.args.empty()) {
                const std::string txt = to_ascii_safe(str(ins.args[0]));
                const std::string hint = ins.args.size() >= 2 ? to_ascii_safe(str(ins.args[1])) : std::string();
                pending_choices_.push_back(ChoiceItem{txt, hint});
            }
            break;
        case OP_START_SELECT:
            if (!pending_choices_.empty()) {
                choosing_ = true;
                choice_sel_ = 0;
            }
            break;
        case OP_ON_FLAG:
            if (!ins.args.empty()) flags_.insert(std::atoi(str(ins.args[0]).c_str()));
            break;
        case OP_ON_GLOBAL_FLAG:
            if (!ins.args.empty()) {
                global_flags_.insert(std::atoi(str(ins.args[0]).c_str()));
                save_global_flags();
            }
            break;
        case OP_IF:
            if (ins.args.size() >= 2 && !eval_condition(str(ins.args[0]))) {
                const std::size_t target = static_cast<std::size_t>(std::atoi(str(ins.args[1]).c_str()));
                pc_ = std::min(target, ops_.size());
            }
            break;
        case OP_JUMP:
            if (!ins.args.empty()) {
                const std::size_t target = static_cast<std::size_t>(std::atoi(str(ins.args[0]).c_str()));
                pc_ = std::min(target, ops_.size());
            }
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
    if (pc_ >= ops_.size() && !waiting_ && !choosing_) ended_ = true;
}

void VnEngine::move_choice(int delta) {
    if (!choosing_ || pending_choices_.empty()) return;
    const int n = static_cast<int>(pending_choices_.size());
    choice_sel_ = (choice_sel_ + delta + n) % n;
}

void VnEngine::toggle_backlog() {
    backlog_open_ = !backlog_open_;
    if (backlog_open_) backlog_scroll_ = 0;
}

void VnEngine::scroll_backlog(int delta) {
    if (!backlog_open_) return;
    const int max_scroll = std::max(0, static_cast<int>(backlog_.size()) - 4);
    backlog_scroll_ = std::max(0, std::min(max_scroll, backlog_scroll_ + delta));
}

void VnEngine::advance() {
    if (backlog_open_) {
        backlog_open_ = false;
        return;
    }
    if (ui_hidden_) {
        ui_hidden_ = false;
        return;
    }
    if (choosing_) {
        last_select_ = choice_sel_ + 1;
        pending_choices_.clear();
        choosing_ = false;
        run_until_pause();
        save_progress();
        return;
    }
    if (ended_) {
        step_scenario(1);
        return;
    }
    if (waiting_ && !line_fully_shown_) {
        line_fully_shown_ = true;
        line_done_elapsed_ = last_elapsed_;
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

void VnEngine::render_choices(float elapsed) const {
    (void)elapsed;
    if (pending_choices_.empty()) return;
    SoftText &st = soft_text();
    const int count = static_cast<int>(pending_choices_.size());
    const int bw = 376;
    const int bh = 34;
    const int gap = 11;
    const int total_h = count * bh + (count - 1) * gap;
    const int x = (kScreenW - bw) / 2;
    const int start_y = (180 - total_h) / 2;

    ui_fill(renderer_, 0, 0, kScreenW, kScreenH, {18, 24, 46, 92});
    for (int i = 0; i < count; ++i) {
        const bool sel = (i == choice_sel_);
        const int y = start_y + i * (bh + gap);
        if (light_theme_) {
            const Rgba bg = sel ? Rgba{72, 122, 210, 238} : Rgba{252, 253, 255, 228};
            const Rgba outer = sel ? Rgba{255, 255, 255, 240} : Rgba{112, 152, 222, 225};
            const Rgba inner = sel ? Rgba{210, 230, 255, 165} : Rgba{180, 204, 242, 130};
            ui_draw_double_card(renderer_, x, y, bw, bh, 12, bg, outer, inner, {28, 56, 118, 62});
            if (sel) {
                ui_draw_ribbon_bow(renderer_, x + 22, y + bh / 2, {255, 255, 255, 220}, {198, 222, 255, 255});
                ui_draw_ribbon_bow(renderer_, x + bw - 22, y + bh / 2, {255, 255, 255, 220}, {198, 222, 255, 255});
            }
        } else {
            const Rgba bg = sel ? Rgba{64, 70, 126, 238} : Rgba{24, 26, 54, 226};
            const Rgba outer = sel ? Rgba{244, 218, 162, 235} : Rgba{152, 168, 222, 195};
            const Rgba inner = sel ? Rgba{244, 218, 162, 120} : Rgba{136, 142, 200, 90};
            ui_draw_double_card(renderer_, x, y, bw, bh, 12, bg, outer, inner, {8, 8, 24, 96});
            if (sel) {
                ui_draw_ribbon_bow(renderer_, x + 22, y + bh / 2, {244, 218, 162, 235}, {255, 248, 232, 255});
                ui_draw_ribbon_bow(renderer_, x + bw - 22, y + bh / 2, {244, 218, 162, 235}, {255, 248, 232, 255});
            }
        }
        const std::string &lbl = pending_choices_[static_cast<std::size_t>(i)].text;
        const Rgba txt_c = (light_theme_ && !sel) ? Rgba{42, 48, 68, 255} : Rgba{252, 253, 255, 255};
        st.draw_center(x + bw / 2, y + 9, lbl, txt_c, 12, FontKind::Body);
    }

    ui_fill_round_rect(renderer_, kScreenW / 2 - 96, start_y + total_h + 12, 192, 19, 9, {22, 32, 62, 172});
    st.draw_center(kScreenW / 2, start_y + total_h + 15, "Up / Down: Choose    X: Confirm", {248, 250, 255, 255},
                   10, FontKind::Body);
}

void VnEngine::render_backlog() const {
    SoftText &st = soft_text();
    const Rgba bg = light_theme_ ? Rgba{250, 252, 255, 236} : Rgba{20, 22, 48, 236};
    const Rgba outer = light_theme_ ? Rgba{94, 138, 214, 230} : Rgba{176, 168, 232, 218};
    const Rgba inner = light_theme_ ? Rgba{168, 196, 240, 145} : Rgba{132, 138, 198, 95};
    const Rgba title_c = light_theme_ ? Rgba{58, 98, 184, 255} : Rgba{244, 218, 162, 255};
    const Rgba txt_c = light_theme_ ? Rgba{42, 48, 68, 255} : Rgba{242, 240, 252, 255};
    const Rgba muted_c = light_theme_ ? Rgba{92, 108, 144, 255} : Rgba{182, 180, 212, 255};
    const Rgba line_c = light_theme_ ? Rgba{172, 198, 238, 180} : Rgba{112, 118, 176, 145};

    ui_draw_double_card(renderer_, 12, 10, kScreenW - 24, kScreenH - 20, 12, bg, outer, inner, {14, 16, 36, 95});
    ui_draw_ribbon_bow(renderer_, 32, 25, title_c, light_theme_ ? Rgba{255, 255, 255, 255} : Rgba{255, 248, 232, 255});
    st.draw(46, 16, "Backlog", title_c, 15, FontKind::Title);
    st.draw(286, 19, "Up / Down: Scroll   O: Close", muted_c, 10, FontKind::Body);
    ui_draw_lace_divider(renderer_, 24, 37, kScreenW - 48, line_c, outer);

    if (backlog_.empty()) {
        st.draw_center(kScreenW / 2, 122, "No dialogue lines yet.", muted_c, 12, FontKind::Body);
        return;
    }

    int y = 44;
    const int end_idx = static_cast<int>(backlog_.size()) - backlog_scroll_;
    const int start_idx = std::max(0, end_idx - 4);
    for (int i = start_idx; i < end_idx && y < kScreenH - 28; ++i) {
        const BacklogEntry &e = backlog_[static_cast<std::size_t>(i)];
        if (!e.speaker.empty()) {
            ui_draw_diamond(renderer_, 28, y + 7, 2, title_c);
            st.draw(36, y, e.speaker, title_c, 11, FontKind::Body);
            y += 14;
        }
        const auto lines = st.wrap_px(e.line, kScreenW - 70, 11, FontKind::Body);
        for (int li = 0; li < static_cast<int>(lines.size()) && li < 3 && y < kScreenH - 24; ++li) {
            st.draw(36, y, lines[static_cast<std::size_t>(li)], txt_c, 11, FontKind::Body);
            y += 13;
        }
        if (i + 1 < end_idx && y < kScreenH - 36) {
            ui_draw_lace_divider(renderer_, 32, y + 5, kScreenW - 64, line_c, muted_c);
        }
        y += 11;
    }
}

namespace {
Rgba character_dialogue_color(const std::string &speaker, bool dark_bg, Rgba fallback) {
    if (speaker.empty()) return fallback;
    const std::string s = lower_str(speaker);
    if (s.find("sora") != std::string::npos)
        return dark_bg ? Rgba{222, 228, 255, 255} : Rgba{64, 72, 138, 255};
    if (s.find("nao") != std::string::npos)
        return dark_bg ? Rgba{194, 228, 255, 255} : Rgba{36, 98, 158, 255};
    if (s.find("akira") != std::string::npos)
        return dark_bg ? Rgba{255, 222, 186, 255} : Rgba{152, 88, 32, 255};
    if (s.find("kazuha") != std::string::npos)
        return dark_bg ? Rgba{232, 206, 255, 255} : Rgba{108, 60, 148, 255};
    if (s.find("motoka") != std::string::npos)
        return dark_bg ? Rgba{204, 242, 212, 255} : Rgba{42, 118, 74, 255};
    if (s.find("ryouhei") != std::string::npos)
        return dark_bg ? Rgba{200, 218, 236, 255} : Rgba{56, 82, 112, 255};
    if (s.find("yahiro") != std::string::npos)
        return dark_bg ? Rgba{248, 204, 212, 255} : Rgba{142, 54, 78, 255};
    return fallback;
}
}  // namespace

void draw_styled_textbox(SDL_Renderer *r, const UiTheme &theme, const TextBoxPrefs &prefs,
                         const std::string &speaker, const std::string &text, float elapsed,
                         bool show_advance_prompt, bool is_end_msg, std::size_t visible_chars) {
    SoftText &st = soft_text();
    const TextBoxPalette pal = resolve_textbox_palette(theme, prefs);
    const FontKind body_kind = display_font_kind(prefs.display_font);
    const Rgba line_color = prefs.color_text ? character_dialogue_color(speaker, pal.dark_bg, pal.text) : pal.text;

    int bw = 456, bh = 80, font_sz = 12, line_h = 16, max_lines = 4;
    if (prefs.size == BoxSizeId::Compact) {
        bw = 440;
        bh = 62;
        font_sz = 11;
        line_h = 14;
        max_lines = 3;
    } else if (prefs.size == BoxSizeId::Large) {
        bw = 464;
        bh = 98;
        font_sz = 13;
        line_h = 17;
        max_lines = 5;
    }
    const int bx = (kScreenW - bw) / 2;
    const int by = kScreenH - bh - 12;

    const Rgba box_shadow = pal.dark_bg ? Rgba{8, 8, 22, static_cast<std::uint8_t>(prefs.opacity_pct * 85 / 100)}
                                        : Rgba{24, 48, 108, static_cast<std::uint8_t>(prefs.opacity_pct * 52 / 100)};
    ui_draw_double_card(r, bx, by, bw, bh, 12, pal.bg, pal.outer, pal.inner, box_shadow);
    ui_draw_ribbon_bow(r, bx + bw / 2, by, pal.outer,
                       pal.dark_bg ? Rgba{252, 244, 222, 255} : Rgba{255, 255, 255, 255});

    const bool soft_shadow = (prefs.opacity_pct <= 55);
    const Rgba txt_shadow = pal.dark_bg ? Rgba{0, 0, 0, 185} : Rgba{255, 255, 255, 195};

    if (!speaker.empty()) {
        const int sp_sz = std::max(11, font_sz);
        const int sw = std::max(84, st.measure_width(speaker, sp_sz, FontKind::Title) + 32);
        ui_fill_round_rect(r, bx + 10, by - 20, sw, 22, 10, pal.speaker_bg);
        ui_stroke_round_rect(r, bx + 10, by - 20, sw, 22, 10, pal.outer);
        ui_draw_diamond(r, bx + 22, by - 9, 3, pal.ribbon);
        st.draw(bx + 30, by - 16, speaker, prefs.color_text ? line_color : pal.speaker_text, sp_sz, FontKind::Title);
    }

    const int pad_x = 18;
    const int pad_y = (prefs.size == BoxSizeId::Compact) ? 10 : 12;
    if (is_end_msg) {
        st.draw_shadow(bx + pad_x, by + pad_y + 2, "End of converted scenario.", pal.text,
                       soft_shadow ? txt_shadow : Rgba{0, 0, 0, 0}, font_sz, body_kind);
        st.draw_shadow(bx + pad_x, by + pad_y + line_h + 4, "Press X for next scene, or O to return home.",
                       pal.speaker_text, soft_shadow ? txt_shadow : Rgba{0, 0, 0, 0}, std::max(10, font_sz - 1),
                       body_kind);
    } else {
        const auto lines = st.wrap_px(text, bw - pad_x * 2, font_sz, body_kind);
        std::size_t budget = visible_chars;
        for (int i = 0; i < static_cast<int>(lines.size()) && i < max_lines; ++i) {
            if (budget == 0) break;
            const std::string &full_line = lines[static_cast<std::size_t>(i)];
            const std::string shown = (budget >= full_line.size()) ? full_line : full_line.substr(0, budget);
            if (budget < full_line.size()) budget = 0;
            else budget -= full_line.size();
            if (soft_shadow) {
                st.draw_shadow(bx + pad_x, by + pad_y + i * line_h, shown, line_color, txt_shadow, font_sz, body_kind);
            } else {
                st.draw(bx + pad_x, by + pad_y + i * line_h, shown, line_color, font_sz, body_kind);
            }
        }
    }

    if (show_advance_prompt) {
        const float pulse = 0.45f + 0.55f * (0.5f + 0.5f * std::sin(elapsed * 4.2f));
        const int dy = static_cast<int>(std::sin(elapsed * 4.2f) * 1.5f);
        ui_draw_diamond(r, bx + bw - 16, by + bh - 14 + dy, 4,
                        {pal.accent.r, pal.accent.g, pal.accent.b, static_cast<std::uint8_t>(pulse * 255.f)});
    }
}

void VnEngine::render(float elapsed) {
    last_elapsed_ = elapsed;

    auto draw_bg_layer = [&](SDL_Texture *tex, bool is_solid, SDL_Color solid, std::uint8_t alpha) {
        SDL_Rect full{0, 0, kScreenW, kScreenH};
        if (!is_solid && tex != nullptr) {
            SDL_SetTextureAlphaMod(tex, alpha);
            SDL_RenderCopy(renderer_, tex, nullptr, &full);
        } else {
            fill(renderer_, 0, 0, kScreenW, kScreenH, solid.r, solid.g, solid.b, alpha);
        }
    };

    fill(renderer_, 0, 0, kScreenW, kScreenH, 0, 0, 0, 255);

    if (bg_fade_active_) {
        const float t = (elapsed - bg_fade_start_) / std::max(0.05f, bg_fade_dur_);
        if (t >= 1.0f) {
            clear_prev_bg();
            if (!blackout_) draw_bg_layer(bg_texture_, bg_is_solid_, bg_solid_, 255);
        } else {
            const float clamped = std::max(0.f, t);
            draw_bg_layer(prev_bg_texture_, prev_bg_is_solid_, prev_bg_solid_, 255);
            draw_bg_layer(bg_texture_, bg_is_solid_, bg_solid_, static_cast<std::uint8_t>(clamped * 255.f));
        }
    } else if (!blackout_) {
        draw_bg_layer(bg_texture_, bg_is_solid_, bg_solid_, 255);
    }

    if (!blackout_) {
        const float char_fade_dur = 0.24f * effects_speed_mul(textbox_prefs_.effects_speed);
        for (const CharSlot &slot : chars_) {
            if (slot.texture == nullptr) continue;
            std::uint8_t alpha = 255;
            if (textbox_prefs_.screen_effects && slot.fade_start >= 0.f) {
                const float ct = (elapsed - slot.fade_start) / std::max(0.06f, char_fade_dur);
                if (ct < 1.f) alpha = static_cast<std::uint8_t>(std::max(0.f, ct) * 255.f);
            }
            SDL_SetTextureAlphaMod(slot.texture, alpha);
            const int cx = kScreenW / 2 + slot.x * kScreenW / 800;
            const int dst_y = kScreenH - slot.h + slot.y * kScreenH / 600;
            SDL_Rect dst{cx - slot.w / 2, dst_y, slot.w, slot.h};
            SDL_RenderCopy(renderer_, slot.texture, nullptr, &dst);
        }
    }

    if (flash_active_) {
        const float ft = (elapsed - flash_start_) / std::max(0.05f, flash_dur_);
        if (ft >= 1.0f) {
            flash_active_ = false;
        } else {
            const std::uint8_t fa = static_cast<std::uint8_t>((1.0f - std::max(0.f, ft)) * 220.f);
            fill(renderer_, 0, 0, kScreenW, kScreenH, flash_color_.r, flash_color_.g, flash_color_.b, fa);
        }
    }

    if (backlog_open_) {
        render_backlog();
        return;
    }

    if (choosing_) {
        render_choices(elapsed);
        return;
    }

    if (ui_hidden_) return;

    // Compute typewriter visible character count & Auto Mode progression.
    std::size_t vis_chars = line_.size();
    const float cps = text_speed_cps(textbox_prefs_.text_speed);
    if (waiting_ && !line_fully_shown_ && cps > 0.f) {
        if (line_start_elapsed_ < 0.f) line_start_elapsed_ = elapsed;
        const float dt = std::max(0.f, elapsed - line_start_elapsed_);
        const std::size_t calc = static_cast<std::size_t>(dt * cps);
        if (calc >= line_.size()) {
            line_fully_shown_ = true;
            line_done_elapsed_ = elapsed;
            vis_chars = line_.size();
        } else {
            vis_chars = calc;
        }
    } else if (waiting_ && line_fully_shown_ && line_done_elapsed_ < 0.f) {
        line_done_elapsed_ = elapsed;
    }

    const float auto_delay = auto_mode_delay_sec(textbox_prefs_.auto_speed);
    if (auto_mode_ && auto_delay > 0.f && waiting_ && line_fully_shown_ && !choosing_ && !backlog_open_) {
        if (elapsed - line_done_elapsed_ >= auto_delay) {
            waiting_ = false;
            run_until_pause();
            save_progress();
        }
    }

    // Soft customizable late-2000s anime VN / lolita lace dialogue window
    const UiTheme &theme = (active_theme_ != nullptr) ? *active_theme_
                                                      : get_theme(light_theme_ ? ThemeId::SoraSky8Bit
                                                                               : ThemeId::NightRabbit);
    draw_styled_textbox(renderer_, theme, textbox_prefs_, speaker_, line_, elapsed, waiting_ && line_fully_shown_,
                        ended_, vis_chars);

    // Delicate top-right translucent pill: scenario + AUTO + Log hint
    SoftText &st = soft_text();
    const TextBoxPalette pal = resolve_textbox_palette(theme, textbox_prefs_);
    const Rgba pill_bg = pal.dark_bg ? Rgba{18, 20, 44, 188} : Rgba{252, 253, 255, 206};
    const Rgba pill_out = pal.dark_bg ? Rgba{170, 168, 224, 145} : Rgba{120, 158, 224, 180};
    const Rgba muted_c = pal.dark_bg ? Rgba{188, 186, 220, 255} : Rgba{94, 110, 148, 255};
    const bool show_auto = (auto_mode_ && auto_delay > 0.f);
    const int pw = show_auto ? 162 : 124;
    ui_fill_round_rect(renderer_, kScreenW - pw - 10, 6, pw, 18, 9, pill_bg);
    ui_stroke_round_rect(renderer_, kScreenW - pw - 10, 6, pw, 18, 9, pill_out);
    st.draw(kScreenW - pw, 9, current_scenario_, muted_c, 10, FontKind::Body);
    if (show_auto) st.draw(kScreenW - 86, 9, "Auto", pal.accent, 10, FontKind::Body);
    st.draw(kScreenW - 50, 9, "Log", pal.accent, 10, FontKind::Body);
}

void VnEngine::save_global_flags() const {
    std::ofstream out(data_dir_ + "/global.dat", std::ios::trunc);
    if (!out) return;
    for (int id : global_flags_) out << id << '\n';
}

void VnEngine::load_global_flags() {
    global_flags_.clear();
    std::ifstream in(data_dir_ + "/global.dat");
    int id = 0;
    while (in >> id) global_flags_.insert(id);
}

namespace {
std::string now_timestamp() {
    const std::time_t t = std::time(nullptr);
    std::tm *lt = std::localtime(&t);
    if (lt == nullptr) return "";
    char buf[64];
    std::snprintf(buf, sizeof buf, "%04d-%02d-%02d %02d:%02d", lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday,
                  lt->tm_hour, lt->tm_min);
    return buf;
}

std::string sanitize_single_line(std::string s, std::size_t max_len) {
    for (char &c : s) {
        if (c == '\r' || c == '\n' || c == '\t') c = ' ';
    }
    if (s.size() > max_len) s = s.substr(0, max_len - 2) + "..";
    return s;
}

std::string slot_path(const std::string &data_dir, int slot) {
    return data_dir + "/save_" + std::to_string(slot) + ".dat";
}

bool write_save_file(const std::string &path, const std::string &scenario, std::size_t pc, const std::string &speaker,
                     const std::string &line, const std::set<int> &flags) {
    std::ofstream out(path, std::ios::trunc);
    if (!out) return false;
    out << scenario << '\n' << pc << '\n';
    out << "T " << now_timestamp() << '\n';
    if (!speaker.empty()) out << "N " << sanitize_single_line(speaker, 32) << '\n';
    if (!line.empty()) out << "L " << sanitize_single_line(line, 64) << '\n';
    for (int id : flags) out << "F " << id << '\n';
    return static_cast<bool>(out);
}

bool read_save_file(const std::string &path, SaveState &out) {
    std::ifstream in(path);
    if (!in) return false;
    out = SaveState{};
    if (!std::getline(in, out.scenario)) return false;
    while (!out.scenario.empty() && (out.scenario.back() == '\r' || out.scenario.back() == '\n')) out.scenario.pop_back();
    if (out.scenario.empty()) return false;
    std::string pc_line;
    if (!std::getline(in, pc_line)) return false;
    out.pc = static_cast<std::size_t>(std::strtoull(pc_line.c_str(), nullptr, 10));
    for (std::string line; std::getline(in, line);) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        if (line.rfind("T ", 0) == 0) out.timestamp = line.substr(2);
        else if (line.rfind("N ", 0) == 0) out.speaker = line.substr(2);
        else if (line.rfind("L ", 0) == 0) out.snippet = line.substr(2);
        else if (line.rfind("F ", 0) == 0) out.flags.push_back(std::atoi(line.c_str() + 2));
    }
    return true;
}
}  // namespace

void VnEngine::save_progress() const {
    if (current_scenario_.empty()) return;
    write_save_file(data_dir_ + "/save.dat", current_scenario_, pc_, speaker_, line_, flags_);
}

bool VnEngine::load_progress(SaveState &out) const {
    return read_save_file(data_dir_ + "/save.dat", out);
}

bool VnEngine::save_slot(int slot) const {
    if (slot < 1 || slot > kSaveSlotCount || current_scenario_.empty()) return false;
    return write_save_file(slot_path(data_dir_, slot), current_scenario_, pc_, speaker_, line_, flags_);
}

bool VnEngine::read_slot_meta(int slot, SaveState &out) const {
    if (slot < 1 || slot > kSaveSlotCount) return false;
    return read_save_file(slot_path(data_dir_, slot), out);
}

bool VnEngine::delete_slot(int slot) const {
    if (slot < 1 || slot > kSaveSlotCount) return false;
    return std::remove(slot_path(data_dir_, slot).c_str()) == 0;
}

bool VnEngine::has_any_slot() const {
    SaveState tmp;
    for (int i = 1; i <= kSaveSlotCount; ++i) {
        if (read_slot_meta(i, tmp)) return true;
    }
    return false;
}

bool VnEngine::load_slot(int slot) {
    SaveState saved;
    if (!read_slot_meta(slot, saved)) return false;
    flags_.clear();
    for (int fid : saved.flags) flags_.insert(fid);
    if (!load_scenario(saved.scenario, 0)) return false;
    while (pc_ < saved.pc && pc_ < ops_.size()) {
        const Instruction &ins = ops_[pc_++];
        if (ins.opcode == OP_CG && !ins.args.empty()) set_bg(str(ins.args[0]), false);
        else if (ins.opcode == OP_CHAR && ins.args.size() >= 4)
            set_char(str(ins.args[0]), std::atoi(str(ins.args[1]).c_str()), std::atoi(str(ins.args[2]).c_str()),
                     std::atoi(str(ins.args[3]).c_str()), false);
        else if (ins.opcode == OP_CLEAR_CHAR) clear_chars(ins.args.empty() ? "" : str(ins.args[0]));
        else if (ins.opcode == OP_BGM && !ins.args.empty()) play_bgm(str(ins.args[0]), 0);
        else if (ins.opcode == OP_STOP_BGM) stop_bgm(0);
        else if (ins.opcode == OP_BLACKOUT) blackout_ = true;
        else if (ins.opcode == OP_ON_FLAG && !ins.args.empty()) flags_.insert(std::atoi(str(ins.args[0]).c_str()));
        else if (ins.opcode == OP_ON_GLOBAL_FLAG && !ins.args.empty())
            global_flags_.insert(std::atoi(str(ins.args[0]).c_str()));
    }
    waiting_ = false;
    run_until_pause();
    return true;
}

}  // namespace lr
