#pragma once
// 2000s-inspired serene Japanese summer piano music player UI for Luminous Rabbit (480x272).
// 100% procedural SDL2 art (sky, drifting clouds, green hills, metallic deck, backlit LCD,
// glowing piano keys, and frosted-glass playlist). Contains NO game assets.

#include "museum.hpp"
#include "vn_engine.hpp"

#include <SDL2/SDL.h>

#include <cstddef>
#include <string>
#include <vector>

namespace lr {

enum class AudioFilter { All = 0, Bgm = 1, Se = 2 };

struct MusicPlayerState {
    AudioFilter filter{AudioFilter::All};
    int sel{};
    int scroll{};
    std::uint32_t play_start_ms{};
    std::string active_name;
    bool active_is_se{};

    void cycle_filter();
    [[nodiscard]] const char *filter_label() const;
    [[nodiscard]] std::vector<const MuseumEntry *> filtered_items(const Museum &museum) const;
};

void render_music_player_2000s(SDL_Renderer *r, const Museum &museum, const VnEngine &vn, MusicPlayerState &state,
                               float elapsed, bool sora_sky = false);

}  // namespace lr
