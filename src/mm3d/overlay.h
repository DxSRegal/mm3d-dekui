// Copyright 2026 MM3D presentation contributors
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <memory>
#include <mutex>
#include <fmt/format.h>
#include "video_core/renderer_vulkan/vk_platform.h"
namespace Vulkan { class Instance; }
struct ImDrawData;
namespace MM3D {
enum class MenuKey;
class Overlay {
public:
    Overlay(); // Settings menu only, without a renderer; see SettingsMenu.
    const ImDrawData* DrawMenu(unsigned width, unsigned height);
    bool MenuClosed() const;
    bool MenuGamepad(MenuKey key, bool down);
    void ShowModsPage();
    unsigned TakeMenuEvents();
    Overlay(const Vulkan::Instance& instance, vk::Format format, unsigned image_count,
            std::mutex* submit_mutex = nullptr);
    ~Overlay(); // caller must drain GPU and join the presentation thread first
    void Draw(vk::CommandBuffer command, vk::Framebuffer framebuffer, unsigned width,
              unsigned height);
    void Presented();
private:
    struct Impl;
    static void CreateContext(Impl& state);
    static void LoadState(Impl& state);
    void Frame(unsigned width, unsigned height);
    std::unique_ptr<Impl> impl;
};
} // namespace MM3D
