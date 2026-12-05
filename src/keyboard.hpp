#pragma once

#include "app.hpp"

#include <memory>

namespace heuz {

class Keyboard {
public:
    Keyboard();
    ~Keyboard();
    void dispatch(App& app);
    bool available() const;

private:
    class Input;
    std::unique_ptr<Input> input_;
};

} // namespace heuz
