// Device input discovery adapted from the CardputerZero Template (MIT).
// SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
// SPDX-FileCopyrightText: 2026 Greg Weir
// SPDX-License-Identifier: MIT
#include "keyboard.hpp"

#if HEUZ_DESKTOP
#include <SDL.h>
#include <mutex>
#else
#include <array>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>
#endif

namespace heuz {
namespace {
#if HEUZ_DESKTOP
Key desktop_key(SDL_Keycode code) {
    switch (code) {
        case SDLK_UP: return Key::up;
        case SDLK_f: return Key::figure;
        case SDLK_DOWN: case SDLK_x: return Key::down;
        case SDLK_RETURN: case SDLK_KP_ENTER: return Key::enter;
        case SDLK_ESCAPE: return Key::back;
        case SDLK_h: case SDLK_HELP: case SDLK_F1: return Key::help;
        case SDLK_n: return Key::next;
        case SDLK_p: return Key::previous;
        case SDLK_m: return Key::bookmark;
        case SDLK_b: return Key::letter_b;
        case SDLK_a: case SDLK_1: case SDLK_KP_1: return Key::one;
        case SDLK_2: case SDLK_KP_2: return Key::two;
        case SDLK_c: case SDLK_3: case SDLK_KP_3: return Key::three;
        case SDLK_d: case SDLK_4: case SDLK_KP_4: return Key::four;
        default: return Key::none;
    }
}
#else
Key device_key(unsigned code) {
    switch (code) {
        case KEY_UP: return Key::up;
        case KEY_F: return Key::figure;
        case KEY_DOWN: case KEY_X: return Key::down;
        case KEY_ENTER: case KEY_KPENTER: return Key::enter;
        case KEY_ESC: return Key::back;
        case KEY_HELP: case KEY_H: case KEY_F1: return Key::help;
        case KEY_N: return Key::next;
        case KEY_P: return Key::previous;
        case KEY_M: return Key::bookmark;
        case KEY_B: return Key::letter_b;
        case KEY_A: case KEY_1: case KEY_KP1: return Key::one;
        case KEY_2: case KEY_KP2: return Key::two;
        case KEY_C: case KEY_3: case KEY_KP3: return Key::three;
        case KEY_D: case KEY_4: case KEY_KP4: return Key::four;
        default: return Key::none;
    }
}
#endif
bool repeats(Key key) {
    return key == Key::up || key == Key::down || key == Key::figure;
}
} // namespace

class Keyboard::Input {
public:
    Input() {
#if HEUZ_DESKTOP
        SDL_StopTextInput();
        SDL_SetEventFilter(filter, this);
#else
        if (const std::string configured = APP_KEY_INPUT_DEVICE; !configured.empty()) {
            add(configured);
            return;
        }
        std::error_code error;
        std::filesystem::directory_iterator dir("/dev/input", error), end;
        for (; !error && dir != end; dir.increment(error)) {
            if (dir->path().filename().string().rfind("event", 0) == 0) add(dir->path());
        }
#endif
    }

    ~Input() {
#if HEUZ_DESKTOP
        SDL_SetEventFilter(nullptr, nullptr);
#else
        for (const int fd : devices_) close(fd);
#endif
    }

    bool available() const {
#if HEUZ_DESKTOP
        return true;
#else
        return !devices_.empty();
#endif
    }

    void dispatch(App& app) {
#if HEUZ_DESKTOP
        std::vector<Key> pending;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            pending.swap(events_);
        }
        for (const auto key : pending) {
            app.key(key);
            if (!app.running()) return;
        }
#else
        for (const int fd : devices_) {
            input_event event{};
            while (read(fd, &event, sizeof(event)) == sizeof(event)) {
                if (event.type != EV_KEY || event.value == 0) continue;
                const auto key = device_key(event.code);
                if (event.value == 1 || repeats(key)) app.key(key);
                if (!app.running()) return;
            }
        }
#endif
    }

private:
#if HEUZ_DESKTOP
    static int filter(void* context, SDL_Event* event) {
        auto& input = *static_cast<Input*>(context);
        if (event->type == SDL_KEYDOWN) {
            const auto key = desktop_key(event->key.keysym.sym);
            if (key != Key::none && (!event->key.repeat || repeats(key))) {
                std::lock_guard<std::mutex> lock(input.mutex_);
                input.events_.push_back(key);
            }
            return 0;
        }
        if (event->type == SDL_KEYUP || event->type == SDL_TEXTINPUT) return 0;
        if (event->type == SDL_QUIT ||
            (event->type == SDL_WINDOWEVENT && event->window.event == SDL_WINDOWEVENT_CLOSE)) {
            std::lock_guard<std::mutex> lock(input.mutex_);
            input.events_.push_back(Key::quit);
            return 0;
        }
        return 1;
    }
    std::vector<Key> events_;
    std::mutex mutex_;
#else
    void add(const std::filesystem::path& path) {
        const int fd = open(path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) return;
        constexpr unsigned bits = 8 * sizeof(unsigned long);
        std::array<unsigned long, KEY_MAX / bits + 1> keys{};
        const auto has = [&](unsigned key) { return keys[key / bits] & (1UL << (key % bits)); };
        if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keys)), keys.data()) >= 0 &&
            ((has(KEY_ENTER) && has(KEY_SPACE) && has(KEY_Q)) || (has(KEY_HELP) && has(KEY_F1)))) {
            devices_.push_back(fd);
        } else {
            close(fd);
        }
    }
    std::vector<int> devices_;
#endif
};

Keyboard::Keyboard() : input_(std::make_unique<Input>()) {}
Keyboard::~Keyboard() = default;
void Keyboard::dispatch(App& app) { input_->dispatch(app); }
bool Keyboard::available() const { return input_->available(); }

} // namespace heuz
