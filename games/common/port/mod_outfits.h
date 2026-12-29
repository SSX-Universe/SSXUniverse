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

// What each player has chosen as each rider, by a name of its own: a text file of lines "<player> <rider> <name>".
class PlayerChoices {
public:
    template <typename Open>
    void load(std::string path, Open open)
    {
        m_path = std::move(path);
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
            if (sscanf(line.c_str(), "%d %d %n", &player, &rider, &length) == 2 && length > 0) m_chosen[{player, rider}] = line.substr((size_t)length);
            at = end + 1;
        }
    }
    std::string of(int player, int rider) const
    {
        const auto it = m_chosen.find({player, rider});
        return it == m_chosen.end() ? std::string() : it->second;
    }
    // Empty for nothing.
    template <typename Open>
    void choose(int player, int rider, const std::string& name, Open open)
    {
        if (name.empty()) m_chosen.erase({player, rider});
        else m_chosen[{player, rider}] = name;
        if (FILE* f = open(m_path, "wb")) {
            for (const auto& [who, what] : m_chosen) fprintf(f, "%d %d %s\n", who.first, who.second, what.c_str());
            fclose(f);
        }
    }

private:
    std::string m_path;
    std::map<std::pair<int, int>, std::string> m_chosen;
};

inline bool name_before(const std::string& x, const std::string& y)
{
    return std::lexicographical_compare(x.begin(), x.end(), y.begin(), y.end(),
                                        [](char l, char r) { return tolower((unsigned char)l) < tolower((unsigned char)r); });
}

class WornOutfits {
public:
    // `keys`: the riders by the game's own numbers, as their files are called. `path`: where what is worn is kept.
    template <typename Open>
    WornOutfits(const std::vector<ModOutfit>& outfits, std::vector<std::string> keys, std::string path, Open open)
        : m_outfits(outfits), m_keys(std::move(keys))
    {
        for (ModOutfit& o : m_outfits) {
            for (auto& [part, file] : o.wears) {
                if (file.find('|') == std::string::npos) file.insert(0, "|"); // as the games ask for a file of an archive
            }
        }
        m_worn.load(std::move(path), open);
    }

    // The numbers of those for a rider, by name.
    std::vector<int> of(int rider) const
    {
        std::vector<int> found;
        for (size_t i = 0; i < m_outfits.size(); i++) {
            if (rider >= 0 && (size_t)rider < m_keys.size() && m_outfits[i].character == m_keys[(size_t)rider]) found.push_back((int)i + 1);
        }
        std::stable_sort(found.begin(), found.end(), [this](int a, int b) { return name_before(m_outfits[(size_t)a - 1].name, m_outfits[(size_t)b - 1].name); });
        return found;
    }
    const char* name(int outfit) const { return outfit > 0 && (size_t)outfit <= m_outfits.size() ? m_outfits[(size_t)outfit - 1].name.c_str() : ""; }

    const ModOutfit* get(int outfit) const { return outfit > 0 && (size_t)outfit <= m_outfits.size() ? &m_outfits[(size_t)outfit - 1] : nullptr; }

    // What a player has on as a rider; 0 for one of the game's own, or if the mod isn't on any more.
    int worn(int player, int rider) const
    {
        const std::string id = m_worn.of(player, rider);
        for (const int i : id.empty() ? std::vector<int>() : of(rider)) {
            if (m_outfits[(size_t)i - 1].id == id) return i;
        }
        return 0;
    }
    template <typename Open>
    void wear(int player, int rider, int outfit, Open open)
    {
        if (worn(player, rider) == outfit) return; // what a mod that is off brings is kept for when it is on again
        m_worn.choose(player, rider, outfit > 0 && (size_t)outfit <= m_outfits.size() ? m_outfits[(size_t)outfit - 1].id : std::string(), open);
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
    PlayerChoices m_worn; // the outfit's id
};

// The boards that players ride beside their rider's own: any other rider's, or one that a mod brings. A board's number
// counts from 1: the game's, rider by rider, then the mods' by name.
class RiddenBoards {
public:
    template <typename Open>
    RiddenBoards(const std::vector<ModBoard>& boards, std::vector<std::string> keys, int boardsEach, std::string path, Open open)
        : m_boards(boards), m_keys(std::move(keys)), m_each(boardsEach)
    {
        for (ModBoard& b : m_boards) b.file.insert(0, "|"); // as the games ask for a file of an archive
        std::stable_sort(m_boards.begin(), m_boards.end(), [](const ModBoard& a, const ModBoard& b) { return name_before(a.name, b.name); });
        m_ridden.load(std::move(path), open);
    }

    int games() const { return (int)m_keys.size() * m_each; }
    int count() const { return (int)m_boards.size(); } // the mods'
    const ModBoard* mod(int board) const { return board > games() && board <= games() + count() ? &m_boards[(size_t)(board - games() - 1)] : nullptr; }

    // 0 for one of the rider's own as the game has it, or if the mod isn't on any more.
    int ridden(int player, int rider) const
    {
        const std::string id = m_ridden.of(player, rider);
        for (int i = 1; !id.empty() && i <= games() + count(); i++) {
            if (name(i) == id) return i;
        }
        return 0;
    }
    template <typename Open>
    void ride(int player, int rider, int board, Open open)
    {
        if (ridden(player, rider) != board) m_ridden.choose(player, rider, name(board), open);
    }

private:
    std::string name(int board) const
    {
        if (const ModBoard* const m = mod(board)) return m->id;
        return board > 0 && board <= games() ? "=" + m_keys[(size_t)(board - 1) / (size_t)m_each] + "/" + std::to_string((board - 1) % m_each + 1) : std::string();
    }

    std::vector<ModBoard> m_boards;
    std::vector<std::string> m_keys;
    int m_each;
    PlayerChoices m_ridden;
};

} // namespace port
