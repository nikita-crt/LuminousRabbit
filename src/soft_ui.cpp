#include "soft_ui.hpp"

#include "fonts_embedded.h"

#include <algorithm>
#include <cmath>

namespace lr {
namespace {

constexpr std::size_t kMaxCacheEntries = 220;

void set_col(SDL_Renderer *r, Rgba c) { SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a); }

std::uint32_t pack_rgba(Rgba c) {
    return (std::uint32_t{c.r} << 24) | (std::uint32_t{c.g} << 16) | (std::uint32_t{c.b} << 8) | c.a;
}

}  // namespace

SoftText &soft_text() {
    static SoftText instance;
    return instance;
}

SoftText::SoftText() = default;
SoftText::~SoftText() { shutdown(); }

bool SoftText::init(SDL_Renderer *renderer) {
    renderer_ = renderer;
    if (TTF_WasInit() == 0 && TTF_Init() != 0) {
        ready_ = false;
        return false;
    }
    ready_ = true;
    // Warm common sizes so the very first frame renders instantaneously.
    get_font(10, FontKind::Body);
    get_font(11, FontKind::Body);
    get_font(12, FontKind::Body);
    get_font(19, FontKind::Title);
    return true;
}

void SoftText::clear_cache() {
    for (auto &kv : cache_) {
        if (kv.second.tex != nullptr) SDL_DestroyTexture(kv.second.tex);
    }
    cache_.clear();
}

void SoftText::shutdown() {
    clear_cache();
    for (auto &kv : fonts_) {
        if (kv.second != nullptr) TTF_CloseFont(kv.second);
    }
    fonts_.clear();
    if (ready_) {
        if (TTF_WasInit() != 0) TTF_Quit();
        ready_ = false;
    }
    renderer_ = nullptr;
}

TTF_Font *SoftText::get_font(int size, FontKind kind) {
    if (!ready_) return nullptr;
    const auto key = std::make_pair(size, kind);
    auto it = fonts_.find(key);
    if (it != fonts_.end()) return it->second;

    const void *mem = nullptr;
    int mem_sz = 0;
    switch (kind) {
    case FontKind::Title:
        mem = kSoftTitleFontData;
        mem_sz = static_cast<int>(kSoftTitleFontSize);
        break;
    case FontKind::Light:
        mem = kSoftLightFontData;
        mem_sz = static_cast<int>(kSoftLightFontSize);
        break;
    case FontKind::Italic:
        mem = kSoftItalicFontData;
        mem_sz = static_cast<int>(kSoftItalicFontSize);
        break;
    case FontKind::Body:
    default:
        mem = kSoftBodyFontData;
        mem_sz = static_cast<int>(kSoftBodyFontSize);
        break;
    }
    SDL_RWops *rw = SDL_RWFromConstMem(mem, mem_sz);
    if (rw == nullptr) return nullptr;
    TTF_Font *font = TTF_OpenFontRW(rw, 1, size);
    if (font != nullptr) {
        TTF_SetFontHinting(font, TTF_HINTING_LIGHT);
        fonts_[key] = font;
    }
    return font;
}

const CachedGlyph *SoftText::get_cached(const std::string &text, int size, FontKind kind, Rgba col) {
    if (!ready_ || renderer_ == nullptr || text.empty()) return nullptr;
    TextCacheKey key{text, size, kind, pack_rgba(col)};
    auto it = cache_.find(key);
    if (it != cache_.end()) return &it->second;

    if (cache_.size() >= kMaxCacheEntries) clear_cache();

    TTF_Font *font = get_font(size, kind);
    if (font == nullptr) return nullptr;
    const SDL_Color sc{col.r, col.g, col.b, 255};
    SDL_Surface *surf = TTF_RenderUTF8_Blended(font, text.c_str(), sc);
    if (surf == nullptr) return nullptr;
    SDL_Texture *tex = SDL_CreateTextureFromSurface(renderer_, surf);
    if (tex == nullptr) {
        SDL_FreeSurface(surf);
        return nullptr;
    }
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    if (col.a < 255) SDL_SetTextureAlphaMod(tex, col.a);
    CachedGlyph g{tex, surf->w, surf->h};
    SDL_FreeSurface(surf);
    auto inserted = cache_.emplace(std::move(key), g);
    return &inserted.first->second;
}

int SoftText::measure_width(const std::string &text, int size, FontKind kind) {
    if (!ready_ || text.empty()) return static_cast<int>(text.size()) * (size * 6 / 10);
    TTF_Font *font = get_font(size, kind);
    if (font == nullptr) return 0;
    int w = 0, h = 0;
    if (TTF_SizeUTF8(font, text.c_str(), &w, &h) != 0) return 0;
    return w;
}

void SoftText::draw(int x, int y, const std::string &text, Rgba col, int size, FontKind kind) {
    const CachedGlyph *g = get_cached(text, size, kind, col);
    if (g == nullptr || g->tex == nullptr) return;
    SDL_Rect dst{x, y, g->w, g->h};
    SDL_RenderCopy(renderer_, g->tex, nullptr, &dst);
}

void SoftText::draw_shadow(int x, int y, const std::string &text, Rgba col, Rgba shadow, int size, FontKind kind) {
    if (shadow.a > 0) draw(x + 1, y + 1, text, shadow, size, kind);
    draw(x, y, text, col, size, kind);
}

void SoftText::draw_center(int cx, int y, const std::string &text, Rgba col, int size, FontKind kind) {
    const int w = measure_width(text, size, kind);
    draw(cx - w / 2, y, text, col, size, kind);
}

std::vector<std::string> SoftText::wrap_px(const std::string &text, int max_w, int size, FontKind kind) {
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
        } else {
            const std::string candidate = cur + " " + word;
            if (measure_width(candidate, size, kind) <= max_w) {
                cur = candidate;
            } else {
                lines.push_back(cur);
                cur = word;
            }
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

void ui_fill(SDL_Renderer *r, int x, int y, int w, int h, Rgba c) {
    if (w <= 0 || h <= 0) return;
    SDL_Rect rc{x, y, w, h};
    set_col(r, c);
    SDL_RenderFillRect(r, &rc);
}

void ui_fill_circle(SDL_Renderer *r, int cx, int cy, int rad, Rgba c) {
    if (rad <= 0) return;
    set_col(r, c);
    for (int dy = -rad; dy <= rad; ++dy) {
        const int dx = static_cast<int>(std::sqrt(static_cast<float>(rad * rad - dy * dy)) + 0.5f);
        SDL_Rect span{cx - dx, cy + dy, dx * 2, 1};
        SDL_RenderFillRect(r, &span);
    }
}

void ui_fill_round_rect(SDL_Renderer *r, int x, int y, int w, int h, int rad, Rgba c) {
    if (w <= 0 || h <= 0) return;
    rad = std::max(0, std::min(rad, std::min(w, h) / 2));
    if (rad == 0) {
        ui_fill(r, x, y, w, h, c);
        return;
    }
    set_col(r, c);
    // Middle solid body
    SDL_Rect mid{x, y + rad, w, h - rad * 2};
    SDL_RenderFillRect(r, &mid);
    // Top & bottom rounded horizontal spans
    for (int dy = 0; dy < rad; ++dy) {
        const float fy = static_cast<float>(rad - dy - 0.5f);
        const int inset = rad - static_cast<int>(std::sqrt(static_cast<float>(rad * rad) - fy * fy) + 0.5f);
        SDL_Rect top{x + inset, y + dy, w - inset * 2, 1};
        SDL_Rect bot{x + inset, y + h - 1 - dy, w - inset * 2, 1};
        SDL_RenderFillRect(r, &top);
        SDL_RenderFillRect(r, &bot);
    }
}

void ui_stroke_round_rect(SDL_Renderer *r, int x, int y, int w, int h, int rad, Rgba c) {
    if (w <= 1 || h <= 1) return;
    rad = std::max(0, std::min(rad, std::min(w, h) / 2));
    set_col(r, c);
    // Straight edges
    SDL_Rect top{x + rad, y, w - rad * 2, 1};
    SDL_Rect bot{x + rad, y + h - 1, w - rad * 2, 1};
    SDL_Rect left{x, y + rad, 1, h - rad * 2};
    SDL_Rect right{x + w - 1, y + rad, 1, h - rad * 2};
    SDL_RenderFillRect(r, &top);
    SDL_RenderFillRect(r, &bot);
    SDL_RenderFillRect(r, &left);
    SDL_RenderFillRect(r, &right);
    // Corner arcs
    for (int dy = 0; dy < rad; ++dy) {
        const float fy = static_cast<float>(rad - dy - 0.5f);
        const int inset = rad - static_cast<int>(std::sqrt(static_cast<float>(rad * rad) - fy * fy) + 0.5f);
        SDL_RenderDrawPoint(r, x + inset, y + dy);
        SDL_RenderDrawPoint(r, x + w - 1 - inset, y + dy);
        SDL_RenderDrawPoint(r, x + inset, y + h - 1 - dy);
        SDL_RenderDrawPoint(r, x + w - 1 - inset, y + h - 1 - dy);
    }
}

void ui_draw_diamond(SDL_Renderer *r, int cx, int cy, int rad, Rgba c) {
    set_col(r, c);
    for (int dy = -rad; dy <= rad; ++dy) {
        const int half = rad - std::abs(dy);
        SDL_Rect span{cx - half, cy + dy, half * 2 + 1, 1};
        SDL_RenderFillRect(r, &span);
    }
}

void ui_draw_ribbon_bow(SDL_Renderer *r, int cx, int cy, Rgba wing, Rgba center) {
    // Dainty minimal lolita bow: two tiny symmetrical triangles + center jewel + tails
    set_col(r, wing);
    for (int dx = 1; dx <= 6; ++dx) {
        const int h = (dx + 1) / 2;
        SDL_Rect lw{cx - dx - 1, cy - h, 1, h * 2 + 1};
        SDL_Rect rw{cx + dx + 1, cy - h, 1, h * 2 + 1};
        SDL_RenderFillRect(r, &lw);
        SDL_RenderFillRect(r, &rw);
    }
    // Delicate diagonal ribbon tails
    SDL_RenderDrawLine(r, cx - 1, cy + 2, cx - 5, cy + 6);
    SDL_RenderDrawLine(r, cx + 1, cy + 2, cx + 5, cy + 6);
    // Tiny center pearl knot
    ui_draw_diamond(r, cx, cy, 2, center);
}

void ui_draw_lace_divider(SDL_Renderer *r, int x, int y, int w, Rgba line_col, Rgba pearl_col) {
    ui_fill(r, x, y, w, 1, line_col);
    for (int px = x + 4; px < x + w - 4; px += 8) {
        ui_fill(r, px, y - 1, 2, 3, pearl_col);
    }
}

void ui_draw_double_card(SDL_Renderer *r, int x, int y, int w, int h, int rad, Rgba bg, Rgba outer, Rgba inner,
                         Rgba shadow) {
    if (shadow.a > 0) ui_fill_round_rect(r, x + 2, y + 3, w, h, rad, shadow);
    ui_fill_round_rect(r, x, y, w, h, rad, bg);
    ui_stroke_round_rect(r, x, y, w, h, rad, outer);
    if (inner.a > 0 && w > 8 && h > 8) {
        ui_stroke_round_rect(r, x + 3, y + 3, w - 6, h - 6, std::max(1, rad - 2), inner);
    }
}

}  // namespace lr
