// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <mutex>
#include <string>
#include <utility>
#include <vector>

// Player mod folders to stack on top of the RomFS of the next game start. Filled by
// the frontend before the game is loaded, read by the NCCH loader. No Qt here.
namespace MM3D::ModLayers {
struct Layer {
    std::string romfs;     // folder with trailing '/', or empty
    std::string romfs_ext; // folder with trailing '/', or empty
};
inline std::mutex mutex;
inline std::vector<Layer> layers; // lowest priority first

inline void Set(std::vector<Layer> next) {
    std::scoped_lock lock{mutex};
    layers = std::move(next);
}
inline std::vector<Layer> Get() {
    std::scoped_lock lock{mutex};
    return layers;
}
} // namespace MM3D::ModLayers
