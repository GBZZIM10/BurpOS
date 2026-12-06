#include "FreeBSD/freebsd_sys.hpp"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace freebsd {

bool is_freebsd() {
    return false;
}

HardwareInfo hardware_info() {
    HardwareInfo out;

#ifdef _WIN32
    out.kernel = "Windows";

    SYSTEM_INFO info{};
    GetNativeSystemInfo(&info);

    switch (info.wProcessorArchitecture) {
        case PROCESSOR_ARCHITECTURE_AMD64:
            out.architecture = "x86_64";
            break;

        case PROCESSOR_ARCHITECTURE_INTEL:
            out.architecture = "x86";
            break;

        case PROCESSOR_ARCHITECTURE_ARM64:
            out.architecture = "ARM64";
            break;

        default:
            out.architecture = "Unknown";
            break;
    }

    char hostname[MAX_COMPUTERNAME_LENGTH + 1]{};
    DWORD size = sizeof(hostname);

    if (GetComputerNameA(hostname, &size)) {
        out.hostname = hostname;
    }
#else
    out.kernel = "Unknown";
    out.architecture = "Unknown";
#endif

    return out;
}

std::vector<std::string> wifi_networks() {
    // A descoberta de redes será implementada pelo serviço de rede.
    return {};
}

bool set_wifi_enabled(bool enabled) {
    (void)enabled;

    // Não altera adaptadores sem autorização do serviço do sistema.
    return false;
}

}