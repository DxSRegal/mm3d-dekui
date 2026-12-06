// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <map>
#ifdef HAVE_SDL2
#ifndef SDL_MAIN_HANDLED
#define SDL_MAIN_HANDLED
#endif
#include <SDL.h>
#endif

namespace MM3D {

// Buttons of all connected game controllers, for the menus around the game.
// SDL itself is initialised by the emulator's input system.
class Pad {
public:
    enum Button : unsigned {
        Up = 1,
        Down = 2,
        Left = 4,
        Right = 8,
        Accept = 16,
        Cancel = 32,
        Previous = 64,
        Next = 128,
        Select = 256,
        Start = 512,
    };

    Pad() = default;
    Pad(const Pad&) = delete;
    Pad& operator=(const Pad&) = delete;
    ~Pad() {
#ifdef HAVE_SDL2
        if (SDL_WasInit(SDL_INIT_GAMECONTROLLER))
            for (const auto& [id, controller] : controllers)
                SDL_GameControllerClose(controller);
#endif
    }

    unsigned Read() {
        unsigned held = 0;
#ifdef HAVE_SDL2
        if (!SDL_WasInit(SDL_INIT_GAMECONTROLLER))
            return held;
        SDL_GameControllerUpdate();
        for (int i = 0; i < SDL_NumJoysticks(); ++i) {
            if (!SDL_IsGameController(i))
                continue;
            const auto id = SDL_JoystickGetDeviceInstanceID(i);
            if (id < 0 || controllers.count(id))
                continue;
            if (auto* controller = SDL_GameControllerOpen(i))
                controllers.emplace(id, controller);
        }
        for (auto it = controllers.begin(); it != controllers.end();) {
            auto* controller = it->second;
            if (!SDL_GameControllerGetAttached(controller)) {
                SDL_GameControllerClose(controller);
                it = controllers.erase(it);
                continue;
            }
            const auto button = [&](SDL_GameControllerButton which, unsigned bit) {
                if (SDL_GameControllerGetButton(controller, which))
                    held |= bit;
            };
            button(SDL_CONTROLLER_BUTTON_DPAD_UP, Up);
            button(SDL_CONTROLLER_BUTTON_DPAD_DOWN, Down);
            button(SDL_CONTROLLER_BUTTON_DPAD_LEFT, Left);
            button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, Right);
            button(SDL_CONTROLLER_BUTTON_A, Accept);
            button(SDL_CONTROLLER_BUTTON_B, Cancel);
            button(SDL_CONTROLLER_BUTTON_LEFTSHOULDER, Previous);
            button(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, Next);
            button(SDL_CONTROLLER_BUTTON_BACK, Select);
            button(SDL_CONTROLLER_BUTTON_START, Start);
            const int x = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTX);
            const int y = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTY);
            if (x < -16000)
                held |= Left;
            if (x > 16000)
                held |= Right;
            if (y < -16000)
                held |= Up;
            if (y > 16000)
                held |= Down;
            ++it;
        }
#endif
        return held;
    }

private:
#ifdef HAVE_SDL2
    std::map<SDL_JoystickID, SDL_GameController*> controllers;
#endif
};

} // namespace MM3D
