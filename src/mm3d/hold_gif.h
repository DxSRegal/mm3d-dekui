// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <cstring>
#include <vector>
#include <QCoreApplication>
#include <QDir>
#include <QImage>
#include <QImageReader>
#include <imgui.h>

namespace MM3D {
// The player's own animation (theme\*loading*.gif) that runs along the hold bar. Its
// frames live in ImGui's font atlas, so no extra Vulkan texture is needed.
class HoldGif {
public:
    static constexpr int MaxFrames = 60, MaxWidth = 256, MaxHeight = 160;

    // Call before the font texture is uploaded.
    void Load(ImFontAtlas& atlas) {
        const QDir folder(QCoreApplication::applicationDirPath() + QStringLiteral("/theme"));
        const auto files = folder.entryInfoList({QStringLiteral("*.gif")}, QDir::Files, QDir::Name);
        if (files.isEmpty())
            return;
        auto file = files.front().absoluteFilePath();
        for (const auto& candidate : files) {
            if (candidate.fileName().contains(QStringLiteral("loading"), Qt::CaseInsensitive)) {
                file = candidate.absoluteFilePath();
                break;
            }
        }
        QImageReader reader(file);
        std::vector<QImage> images;
        std::vector<int> delays;
        // A long animation keeps every second (third, ...) frame and the same speed.
        const int total = std::max(1, reader.imageCount());
        const int step = (total + MaxFrames - 1) / MaxFrames;
        int index = 0, delay = 0;
        while (index < 2000 && static_cast<int>(images.size()) < MaxFrames && reader.canRead()) {
            QImage image = reader.read();
            if (image.isNull())
                break;
            const int next = reader.nextImageDelay();
            delay += next > 10 ? next : 100;
            if (index++ % step != 0) {
                if (!delays.empty())
                    delays.back() += delay;
                delay = 0;
                continue;
            }
            if (image.width() > MaxWidth || image.height() > MaxHeight)
                image = image.scaled(MaxWidth, MaxHeight, Qt::KeepAspectRatio,
                                     Qt::SmoothTransformation);
            images.push_back(image.convertToFormat(QImage::Format_RGBA8888));
            delays.push_back(delay);
            delay = 0;
        }
        if (images.empty() || images.front().isNull())
            return;
        atlas.TexDesiredWidth = 2048;
        std::vector<int> rects;
        for (const auto& image : images)
            rects.push_back(atlas.AddCustomRectRegular(image.width(), image.height()));
        unsigned char* pixels{};
        int width{}, height{};
        atlas.GetTexDataAsRGBA32(&pixels, &width, &height);
        if (!pixels)
            return;
        for (std::size_t i = 0; i < images.size(); ++i) {
            const ImFontAtlasCustomRect* rect = atlas.GetCustomRectByIndex(rects[i]);
            const auto& image = images[i];
            if (!rect->IsPacked() || rect->Width < image.width() || rect->Height < image.height())
                return Clear();
            for (int y = 0; y < image.height(); ++y)
                std::memcpy(pixels + (std::size_t(rect->Y + y) * width + rect->X) * 4,
                            image.constScanLine(y), std::size_t(image.width()) * 4);
            Frame frame;
            atlas.CalcCustomRectUV(rect, &frame.uv0, &frame.uv1);
            length += delays[i];
            frame.end = length;
            frames.push_back(frame);
        }
        aspect = float(images.front().width()) / float(images.front().height());
    }

    bool Empty() const {
        return frames.empty();
    }
    float Aspect() const {
        return aspect;
    }
    void Draw(ImDrawList& draw, ImTextureID texture, double seconds, ImVec2 min, ImVec2 max) const {
        if (frames.empty() || length <= 0)
            return;
        const int at = static_cast<int>(static_cast<long long>(seconds * 1000.0) % length);
        const auto frame = std::find_if(frames.begin(), frames.end(),
                                        [&](const Frame& f) { return at < f.end; });
        const Frame& shown = frame == frames.end() ? frames.back() : *frame;
        draw.AddImage(texture, min, max, shown.uv0, shown.uv1);
    }

private:
    struct Frame {
        ImVec2 uv0, uv1;
        int end{};
    };
    void Clear() {
        frames.clear();
        length = 0;
    }
    std::vector<Frame> frames;
    int length{};
    float aspect{1.f};
};
} // namespace MM3D
