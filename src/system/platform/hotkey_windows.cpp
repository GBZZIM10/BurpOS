#include "system/hotkey.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace burpos::platform {

bool exit_keys_down() {
    auto down = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
    return down(VK_CONTROL) && down(VK_MENU) && down(VK_BACK);
}

}  // namespace burpos::platform
