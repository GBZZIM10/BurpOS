#include "system/hotkey.hpp"

namespace burpos::platform {

// Sem hook global de teclado portavel no FreeBSD/X11 sem dependencias extras.
// A saida do navegador usa o combo do controle (Guide ou Select+Start).
bool exit_keys_down() { return false; }

}  // namespace burpos::platform
