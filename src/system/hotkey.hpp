#pragma once
// hotkey.hpp - atalho de teclado GLOBAL (funciona mesmo com outro app em primeiro plano).
// Windows: Ctrl+Alt+Backspace. FreeBSD: sem suporte (use o combo do controle).

namespace burpos::platform {
bool exit_keys_down();
}
