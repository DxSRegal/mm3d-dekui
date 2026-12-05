// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <atomic>
#include <cstdint>
#include <optional>

// Discord Rich Presence: settings flags, current-scene lookup and German texts.
namespace MM3D::DiscordArea {
inline std::atomic<bool> enabled{false}, show_area{true};

struct Text {
    const char* activity;
    const char* area;
};

constexpr int Menu = -1;

// Same play-context chain and scene offset the camera and dungeon-map features use.
template <class M>
int ReadScene(M& m) {
    const auto pointer = [](std::uint32_t p, std::uint32_t size) {
        return p >= 0x100000 && !(p & 3) && p < 0x40000000 && size <= 0x40000000 - p;
    };
    const auto context = m.Read(0x72f5c0);
    if (!context || !pointer(*context, 0x170))
        return Menu;
    const auto game = m.Read(*context + 0x16c);
    if (!game || !pointer(*game, 0x14c))
        return Menu;
    const auto type = m.Read(*game + 0x13c), scene = m.Read(*game + 0x148);
    if (!type || ((*type >> 8) & 255) != 4 || !scene || (*scene & 0xffff) > 0x74)
        return Menu;
    return static_cast<int>(*scene & 0xffff);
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
    case 0x64: return {Wild, "Wälder der Mysterien"};
    default: return {"Reist durch Termina", "Irgendwo in Termina"};
    }
}
} // namespace MM3D::DiscordArea
