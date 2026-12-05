// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <optional>

// Discord Rich Presence: settings flags, current-scene lookup and German texts.
namespace MM3D::DiscordArea {
inline std::atomic<bool> enabled{false}, show_area{true}, show_stats{true};
// Counts mouse, touch and keyboard events on the game window, for AFK detection.
inline std::atomic<std::uint32_t> input_events{0};

struct Text {
    const char* activity;
    const char* area;
};

constexpr int Menu = -1;

struct State {
    int type = -1;  // Native state type: 3/5 prepare title screen, 4 play, 6 file select.
    int scene = -1; // Only set for the play state.
};

// Same play-context chain and scene offset the camera and dungeon-map features use.
template <class M>
State ReadState(M& m) {
    const auto pointer = [](std::uint32_t p, std::uint32_t size) {
        return p >= 0x100000 && !(p & 3) && p < 0x40000000 && size <= 0x40000000 - p;
    };
    State out;
    const auto context = m.Read(0x72f5c0);
    if (!context || !pointer(*context, 0x170))
        return out;
    const auto game = m.Read(*context + 0x16c);
    if (!game || !pointer(*game, 0x14c))
        return out;
    const auto type = m.Read(*game + 0x13c);
    if (!type)
        return out;
    out.type = static_cast<int>((*type >> 8) & 255);
    const auto scene = m.Read(*game + 0x148);
    if (out.type == 4 && scene && (*scene & 0xffff) <= 0x74)
        out.scene = static_cast<int>(*scene & 0xffff);
    return out;
}

// Places the title screen is known not to report, so seeing one means a save is being played.
inline bool ProvesGameplay(int scene) {
    switch (scene) {
    case 0x6c: case 0x6d: case 0x6e: case 0x6f: case 0x70: case 0x63: case 0x19: case 0x2d:
        return true;
    default:
        return false;
    }
}

// The title screen runs the play state too, so its scene must not count as the player's area.
// Feed every observed state; returns Menu until a file was picked.
class Tracker {
public:
    // A loaded save state resumes gameplay without passing the file select screen.
    void StateLoaded() {
        file_selected = true;
    }
    int Update(const State& state) {
        if (state.type == 3 || state.type == 5) {
            in_game = file_selected = false;
        } else if (state.type == 6) {
            in_game = false;
            file_selected = true;
        } else if (state.type == 4 && (file_selected || ProvesGameplay(state.scene))) {
            in_game = true;
        }
        if (!in_game)
            return Menu;
        // Day transitions, save screens and cutscene stages keep the last area.
        if (state.type == 4 && state.scene >= 0 && state.scene != 0x08)
            area = state.scene;
        return area;
    }

private:
    bool in_game = false, file_selected = false;
    int area = Menu;
};

// Current health, maximum health and wallet in the save data (16 units per heart).
// Empty if the values are unreadable or implausible.
template <class M>
std::string ReadStats(M& m) {
    const auto max_word = m.Read(0x775310), health_word = m.Read(0x775314),
               wallet_word = m.Read(0x775318);
    if (!max_word || !health_word || !wallet_word)
        return {};
    const unsigned max = *max_word >> 16, health = *health_word & 0xffff,
                   rupees = *wallet_word & 0xffff;
    if (max < 16 || max > 20 * 16 || health > max || rupees > 9999)
        return {};
    const auto hearts = [](unsigned units) {
        static constexpr const char* part[] = {"", ",25", ",5", ",75"};
        const unsigned quarters = (units + 3) / 4;
        return std::to_string(quarters / 4) + part[quarters % 4];
    };
    std::string out = hearts(health) + "/" + hearts(max) + " Herzen · " +
                      std::to_string(rupees) + (rupees == 1 ? " Rubin" : " Rubine");
    // 24 mask inventory slots; item ids 0x32..0x49 are masks, 0xff is empty.
    unsigned masks = 0;
    for (std::uint32_t at = 0x77536c; at < 0x77536c + 24; at += 4) {
        const auto word = m.Read(at);
        if (!word)
            return out;
        for (int byte = 0; byte < 4; ++byte) {
            const unsigned id = (*word >> (byte * 8)) & 255;
            masks += id >= 0x32 && id <= 0x49;
        }
    }
    return out + " · " + std::to_string(masks) + (masks == 1 ? " Maske" : " Masken");
}

inline constexpr const char* AwayTexts[] = {
    "Der Mond wartet nicht",
    "Noch drei Tage ...",
    "Die Zeit läuft. Du nicht.",
    "Der Mond schaut schon komisch.",
    "Nicht mal die Zeit wartet auf dich.",
};
constexpr unsigned AwayTextCount = sizeof(AwayTexts) / sizeof(AwayTexts[0]);

// Next text index from a random number, never repeating the previous one.
inline unsigned NextAwayText(unsigned previous, unsigned random) {
    return (previous + 1 + random % (AwayTextCount - 1)) % AwayTextCount;
}

// No button or stick direction for this long counts as away.
class Idle {
public:
    static constexpr long long Limit = 5 * 60;
    // buttons: held buttons and stick directions; events: running count of other input.
    bool Update(std::uint32_t buttons, long long seconds, std::uint32_t events = 0) {
        if (!started || buttons != previous || buttons || events != previous_events)
            since = seconds;
        started = true;
        previous = buttons;
        previous_events = events;
        return seconds - since >= Limit;
    }

private:
    bool started = false;
    std::uint32_t previous = 0, previous_events = 0;
    long long since = 0;
};

inline Text Describe(int scene);

// First Discord line: only the place.
inline std::string Location(int scene) {
    return scene == Menu ? "Im Hauptmenü" : Describe(scene).area;
}

// Scene numbers follow Project Restoration's game/scene.h.
inline Text Describe(int scene) {
    constexpr const char* Town = "Erkundet die Stadt";
    constexpr const char* Wild = "Streift durch Termina";
    constexpr const char* Dungeon = "Kämpft sich durch einen Tempel";
    constexpr const char* Boss = "Stellt sich einem Boss";
    constexpr const char* Indoor = "Schaut sich um";
    switch (scene) {
    case Menu: return {"Im Hauptmenü", "Die Uhr steht noch still"};
    case 0x6f: return {Town, "Süd-Unruh-Stadt"};
    case 0x6e: return {Town, "Nord-Unruh-Stadt"};
    case 0x6c: return {Town, "Ost-Unruh-Stadt"};
    case 0x6d: return {Town, "West-Unruh-Stadt"};
    case 0x70: return {Town, "Waschplatz"};
    case 0x63: return {Indoor, "Im Uhrturm"};
    case 0x19: return {"Die Zeit läuft ab", "Auf dem Uhrturm"};
    case 0x15: return {"Macht eine Pause", "Milchbar"};
    case 0x61: return {"Ruht sich aus", "Gasthof \"Zum Eintopf\""};
    case 0x0e: case 0x0d: return {Indoor, "Kuriositätenladen"};
    case 0x68: return {Indoor, "Bomben-Shop"};
    case 0x39: return {"Versucht sein Glück", "Lotterie"};
    case 0x54: return {"Trainiert", "Dojo des Schwertmeisters"};
    case 0x2d: case 0x73: case 0x74: return {Wild, "Ebene von Termina"};
    case 0x29: return {"Beobachtet den Mond", "Observatorium"};
    case 0x40: case 0x45: case 0x00: return {Wild, "Sümpfe des Vergessens"};
    case 0x2b: case 0x3e: return {Indoor, "Deku-Palast"};
    case 0x46: return {Wild, "Dämmerwald"};
    case 0x1b: return {Dungeon, "Dämmerwald-Tempel"};
    case 0x1f: return {Boss, "Dämmerwald-Tempel"};
    case 0x1c: case 0x50: case 0x5a: return {Wild, "Bergsiedlung"};
    case 0x48: case 0x4d: case 0x5d: case 0x5e: return {Wild, "Goronendorf"};
    case 0x5b: case 0x5c: return {Wild, "Pic Hibernia"};
    case 0x21: return {Dungeon, "Pic-Hibernia-Tempel"};
    case 0x44: return {Boss, "Pic-Hibernia-Tempel"};
    case 0x6b: return {"Rollt um die Wette", "Goronen-Rennbahn"};
    case 0x22: case 0x35: case 0x10: case 0x6a: return {Wild, "Romani Ranch und Umgebung"};
    case 0x37: case 0x38: case 0x25: return {Wild, "Schädelbucht"};
    case 0x14: case 0x23: case 0x3b: return {"Schleicht herum", "Piratenfestung"};
    case 0x49: return {Dungeon, "Schädelbucht-Tempel"};
    case 0x5f: return {Boss, "Schädelbucht-Tempel"};
    case 0x71: case 0x72: return {"Angelt in Ruhe", "Angelweiher"};
    case 0x53: case 0x13: return {Wild, "Ikana-Canyon"};
    case 0x43: return {"Gruselt sich ein wenig", "Friedhof von Ikana"};
    case 0x0c: return {"Gruselt sich ein wenig", "Unter dem Friedhof"};
    case 0x4b: return {"Tastet sich durchs Dunkel", "Unter dem Brunnen"};
    case 0x1d: return {Indoor, "Ruinen von Ikana"};
    case 0x56: return {Boss, "Ruinen von Ikana"};
    case 0x58: case 0x59: return {"Klettert nach oben", "Felsenturm"};
    case 0x16: case 0x18: return {Dungeon, "Felsenturm-Tempel"};
    case 0x36: return {Boss, "Felsenturm-Tempel"};
    case 0x67: return {"Das Ende naht", "Auf dem Mond"};
    case 0x0b: return {"Das letzte Gefecht", "Auf dem Mond"};
    case 0x26: return {"Besucht eine Fee", "Feen-Quelle"};
    case 0x07: return {Indoor, "In einer Grotte"};
    case 0x1e: return {"Spielt eine Runde", "Deku-Spielplatz"};
    case 0x52: return {Indoor, "Deku-Schrein"};
    case 0x33: case 0x4c: return {Indoor, "Höhle der Zoras"};
    case 0x64: return {Wild, "Wälder der Mysterien"};
    case 0x0a: return {Indoor, "Trankladen"};
    case 0x11: return {"Spielt eine Runde", "Honey & Darlings Laden"};
    case 0x12: return {Indoor, "Haus des Bürgermeisters"};
    case 0x17: return {"Spielt eine Runde", "Schatzkisten-Spiel"};
    case 0x1a: return {Indoor, "Weg nach Termina"};
    case 0x20: return {"Spielt eine Runde", "Schießbude in Unruh-Stadt"};
    case 0x24: return {"Spielt eine Runde", "Schießbude im Sumpf"};
    case 0x27: return {Dungeon, "Spinnenhaus im Sumpf"};
    case 0x28: return {Dungeon, "Spinnenhaus am Meer"};
    case 0x2a: case 0x3f: case 0x47: case 0x66: return {"Stellt sich einer Prüfung", "Auf dem Mond"};
    case 0x2c: return {Indoor, "Bergschmiede"};
    case 0x2e: return {Indoor, "Postamt"};
    case 0x2f: return {Indoor, "Meeresforschungslabor"};
    case 0x30: return {Indoor, "Dampés Haus"};
    case 0x32: return {Indoor, "Goronen-Schrein"};
    case 0x34: return {Indoor, "Handelsposten"};
    case 0x3c: return {Indoor, "Fischerhütte"};
    case 0x3d: return {Indoor, "Goronen-Laden"};
    case 0x41: return {"Spielt eine Runde", "Hunderennbahn"};
    case 0x42: return {Indoor, "Hühnerhof"};
    case 0x4a: return {Wild, "Stromschnellen"};
    case 0x4e: return {"Gruselt sich ein wenig", "Goronen-Friedhof"};
    case 0x4f: return {"Schleicht herum", "Sakons Versteck"};
    case 0x51: return {"Gruselt sich ein wenig", "Geisterhütte"};
    case 0x55: return {Indoor, "Spieluhrhaus"};
    case 0x57: return {Indoor, "Touristen-Information"};
    case 0x60: return {Dungeon, "Geheimer Schrein"};
    case 0x62: return {Wild, "Schädelbucht"};
    case 0x65: return {Wild, "Verlorene Wälder"};
    case 0x69: return {Indoor, "Bei den Giganten"};
    default: return {"Reist durch Termina", "Irgendwo in Termina"};
    }
}
} // namespace MM3D::DiscordArea
