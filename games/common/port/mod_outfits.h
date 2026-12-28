// The outfits that mods bring, for a game's port: which there are for a rider, and which of them each player has on. That is
// kept in the port's save folder by the mods' own names, since the game's saves only know its own outfits. An outfit's number
// counts from 1, in the order of the mods' list; it goes with a rider's textures on their way to the loader, as thousands on
// top of the game's own number for them (tagged, game_texture and outfit_of).
#pragma once

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "mod_files.h"

namespace port {

constexpr int kOutfitTag = 1000; // more than any game's textures of a kind

inline int tagged(int texture, int outfit) { return texture < 0 || outfit <= 0 ? texture : texture + outfit * kOutfitTag; }
inline int game_texture(int texture) { return texture < 0 ? texture : texture % kOutfitTag; }
inline int outfit_of(int texture) { return texture < 0 ? 0 : texture / kOutfitTag; }

class WornOutfits {
public:
    // `keys`: the riders by the game's own numbers, as their files are called. `path`: where what is worn is kept.
    template <typename Open>
    WornOutfits(const std::vector<ModOutfit>& outfits, std::vector<std::string> keys, std::string path, Open open)
        : m_outfits(outfits), m_keys(std::move(keys)), m_path(std::move(path))
    {
        for (ModOutfit& o : m_outfits) {
            for (auto& [part, file] : o.wears) file.insert(0, "|"); // as the games ask for a file of an archive
        }
        std::string text;
        if (FILE* f = open(m_path, "rb")) {
            char bytes[4096];
            for (size_t got; text.size() < 1 << 20 && (got = fread(bytes, 1, sizeof(bytes), f)) > 0;) text.append(bytes, got);
            fclose(f);
        }
        for (size_t at = 0; at < text.size();) {
            size_t end = text.find('\n', at);
            if (end == std::string::npos) end = text.size();
            int player = 0, rider = 0, length = 0;
            const std::string line = text.substr(at, end - at);
            if (sscanf(line.c_str(), "%d %d %n", &player, &rider, &length) == 2 && length > 0) m_worn[{player, rider}] = line.substr((size_t)length);
            at = end + 1;
        }
    }

    // The numbers of those for a rider, by name.
    std::vector<int> of(int rider) const
    {
        std::vector<int> found;
        for (size_t i = 0; i < m_outfits.size(); i++) {
            if (rider >= 0 && (size_t)rider < m_keys.size() && m_outfits[i].character == m_keys[(size_t)rider]) found.push_back((int)i + 1);
        }
        std::stable_sort(found.begin(), found.end(), [this](int a, int b) {
            const std::string &x = m_outfits[(size_t)a - 1].name, &y = m_outfits[(size_t)b - 1].name;
            return std::lexicographical_compare(x.begin(), x.end(), y.begin(), y.end(),
                                                [](char l, char r) { return tolower((unsigned char)l) < tolower((unsigned char)r); });
        });
        return found;
    }
    const char* name(int outfit) const { return outfit > 0 && (size_t)outfit <= m_outfits.size() ? m_outfits[(size_t)outfit - 1].name.c_str() : ""; }

    // What a player has on as a rider; 0 for one of the game's own, or if the mod isn't on any more.
    int worn(int player, int rider) const
    {
        const auto it = m_worn.find({player, rider});
        if (it == m_worn.end()) return 0;
        for (const int i : of(rider)) {
            if (m_outfits[(size_t)i - 1].id == it->second) return i;
        }
        return 0;
    }
    template <typename Open>
    void wear(int player, int rider, int outfit, Open open)
    {
        if (worn(player, rider) == outfit) return; // what a mod that is off brings is kept for when it is on again
        if (outfit > 0 && (size_t)outfit <= m_outfits.size()) m_worn[{player, rider}] = m_outfits[(size_t)outfit - 1].id;
        else m_worn.erase({player, rider});
        if (FILE* f = open(m_path, "wb")) {
            for (const auto& [who, id] : m_worn) fprintf(f, "%d %d %s\n", who.first, who.second, id.c_str());
            fclose(f);
        }
    }

    // The file to load for a texture: the outfit's in place of the game's `own` ("|data/char/mac1_suit.ssh"), if it has one.
    const char* file(int texture, const char* own) const
    {
        const int outfit = outfit_of(texture);
        const char* const part = outfit > 0 && own ? strrchr(own, '_') : nullptr;
        if (!part || (size_t)outfit > m_outfits.size()) return own;
        const std::string wanted(part + 1, strcspn(part + 1, "."));
        for (const auto& [of, file] : m_outfits[(size_t)outfit - 1].wears) {
            if (of == wanted) return file.c_str();
        }
        return own;
    }

private:
    std::vector<ModOutfit> m_outfits;
    std::vector<std::string> m_keys;
    std::string m_path;
    std::map<std::pair<int, int>, std::string> m_worn; // by player and rider: the outfit's id
};

} // namespace port
