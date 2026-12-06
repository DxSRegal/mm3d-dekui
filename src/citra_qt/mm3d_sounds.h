// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <chrono>
#include <vector>
#include <QCoreApplication>
#include <QDir>
#include <QString>
#ifdef HAVE_SDL2
#ifndef SDL_MAIN_HANDLED
#define SDL_MAIN_HANDLED
#endif
#include <SDL.h>
#endif
#include "common/logging/log.h"
#include "mm3d/reverb.h"

namespace MM3D {

// Start screen sounds from the player's own theme\sounds folder. A sound is found by
// a word in its file name; a missing file simply stays silent.
class MenuSounds {
public:
    enum Id { Move, Select, Back, Bell, Close, Count };

    MenuSounds() {
#ifdef HAVE_SDL2
        const QDir folder(QCoreApplication::applicationDirPath() + QStringLiteral("/theme/sounds"));
        const auto files =
            folder.entryInfoList({QStringLiteral("*.wav")}, QDir::Files, QDir::Name);
        if (files.isEmpty() || SDL_InitSubSystem(SDL_INIT_AUDIO) != 0)
            return;
        initialized = true;
        SDL_AudioSpec wanted{};
        wanted.freq = rate;
        wanted.format = AUDIO_F32SYS;
        wanted.channels = 2;
        wanted.samples = 512;
        device = SDL_OpenAudioDevice(nullptr, 0, &wanted, nullptr, 0);
        if (!device) {
            LOG_WARNING(Frontend, "Menu sounds unavailable: {}", SDL_GetError());
            return;
        }
        static constexpr const char* words[Count] = {"move", "select", "back", "bell", "close"};
        for (int id = 0; id < Count; ++id) {
            for (const auto& file : files) {
                if (!file.completeBaseName().contains(QString::fromLatin1(words[id]),
                                                      Qt::CaseInsensitive))
                    continue;
                sounds[id] = Load(file.absoluteFilePath());
                sounds[id] = Reverb(sounds[id], rate,
                                    id == Bell || id == Close ? Hall{} : LightHall);
                break;
            }
        }
        SDL_PauseAudioDevice(device, 0);
#endif
    }
    ~MenuSounds() {
#ifdef HAVE_SDL2
        if (device)
            SDL_CloseAudioDevice(device);
        if (initialized)
            SDL_QuitSubSystem(SDL_INIT_AUDIO);
#endif
    }
    MenuSounds(const MenuSounds&) = delete;
    MenuSounds& operator=(const MenuSounds&) = delete;

    // Replaces whatever is playing and returns the length in milliseconds.
    int Play(Id id) {
#ifdef HAVE_SDL2
        const auto& sound = sounds[id];
        if (!device || sound.empty())
            return 0;
        // Hover sounds follow each other at least a tenth of a second apart.
        const auto now = std::chrono::steady_clock::now();
        if (id == Move && now - last_play < std::chrono::milliseconds(100))
            return 0;
        last_play = now;
        SDL_ClearQueuedAudio(device);
        SDL_QueueAudio(device, sound.data(), Uint32(sound.size() * sizeof(float)));
        return int(sound.size() / 2 * 1000 / rate);
#else
        (void)id;
        return 0;
#endif
    }

private:
    static constexpr int rate = 48000;
#ifdef HAVE_SDL2
    static std::vector<float> Load(const QString& path) {
        SDL_AudioSpec spec{};
        Uint8* data{};
        Uint32 size{};
        // Long files are not menu sounds; refuse them instead of filling the memory.
        std::vector<float> result;
        if (!SDL_LoadWAV(path.toUtf8().constData(), &spec, &data, &size)) {
            LOG_WARNING(Frontend, "Unreadable menu sound: {}", SDL_GetError());
            return result;
        }
        if (size < 16u * 1024 * 1024) {
            if (auto* stream = SDL_NewAudioStream(spec.format, spec.channels, spec.freq,
                                                  AUDIO_F32SYS, 2, rate)) {
                SDL_AudioStreamPut(stream, data, int(size));
                SDL_AudioStreamFlush(stream);
                const int bytes = SDL_AudioStreamAvailable(stream);
                if (bytes > 0) {
                    result.resize(std::size_t(bytes) / sizeof(float));
                    const int got = SDL_AudioStreamGet(stream, result.data(), bytes);
                    result.resize(got > 0 ? std::size_t(got) / sizeof(float) : 0);
                }
                SDL_FreeAudioStream(stream);
            }
        }
        SDL_FreeWAV(data);
        return result;
    }
    SDL_AudioDeviceID device{};
    bool initialized{false};
    std::chrono::steady_clock::time_point last_play{};
#endif
    std::array<std::vector<float>, Count> sounds;
};

} // namespace MM3D
