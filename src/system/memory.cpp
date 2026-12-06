#include "memory.hpp"

#include <cstdint>
#include <vector>

#ifdef _WIN32
    #define WIN32_LEAN_AND_MEAN
    #include <windows.h>
#else
    #include <sys/types.h>
    #include <sys/sysctl.h>
#endif

MemoryMonitor::MemoryMonitor() {
    page_size_cache = 4096;
    total_mb_cache = 0;
    inicializar_info_estatica();
}

std::string MemoryMonitor::ler_string_sysctl(const char* nome) {
#ifdef _WIN32
    (void)nome;
    return "Desconhecido";
#else
    size_t tamanho = 0;

    if (sysctlbyname(nome, nullptr, &tamanho, nullptr, 0) != 0 ||
        tamanho == 0) {
        return "Desconhecido";
    }

    std::vector<char> buffer(tamanho);

    if (sysctlbyname(nome, buffer.data(), &tamanho,
                     nullptr, 0) == 0) {
        return std::string(buffer.data());
    }

    return "Desconhecido";
#endif
}

template <typename T>
bool MemoryMonitor::ler_valor_sysctl(const char* nome, T& valor) {
#ifdef _WIN32
    (void)nome;
    (void)valor;
    return false;
#else
    size_t tamanho = sizeof(T);

    return sysctlbyname(nome, &valor, &tamanho,
                        nullptr, 0) == 0;
#endif
}

void MemoryMonitor::inicializar_info_estatica() {
#ifdef _WIN32
    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);

    if (GlobalMemoryStatusEx(&memory)) {
        total_mb_cache =
            memory.ullTotalPhys / (1024ULL * 1024ULL);
    }

    hypervisor_cache = "Windows";

#else
    const std::string vm_guest =
        ler_string_sysctl("kern.vm_guest");

    if (vm_guest == "vbox") {
        hypervisor_cache = "VirtualBox (VM)";
    } else if (vm_guest == "none" ||
               vm_guest == "Desconhecido") {
        hypervisor_cache = "Hardware Real";
    } else {
        hypervisor_cache = "VM (" + vm_guest + ")";
    }

    if (!ler_valor_sysctl("hw.pagesize", page_size_cache) ||
        page_size_cache <= 0) {
        page_size_cache = 4096;
    }

    uint64_t physical_memory = 0;

    if (ler_valor_sysctl("hw.physmem", physical_memory)) {
        total_mb_cache =
            physical_memory / (1024ULL * 1024ULL);
    } else {
        total_mb_cache = 0;
    }
#endif
}

MemoryStatus MemoryMonitor::atualizar() {
    MemoryStatus status{};

    status.hypervisor = hypervisor_cache;
    status.total_mb = total_mb_cache;

#ifdef _WIN32
    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);

    if (GlobalMemoryStatusEx(&memory)) {
        const uint64_t mb = 1024ULL * 1024ULL;

        status.total_mb = memory.ullTotalPhys / mb;
        status.disponivel_mb = memory.ullAvailPhys / mb;

        status.usada_mb =
            status.total_mb > status.disponivel_mb
            ? status.total_mb - status.disponivel_mb
            : 0;

        status.cache_mb = 0;
        status.wired_mb = 0;

        if (status.total_mb > 0) {
            status.uso_total_percent =
                100.0 * static_cast<double>(status.usada_mb) /
                static_cast<double>(status.total_mb);
        }
    }

#else
    unsigned int free_pages = 0;
    unsigned int inactive_pages = 0;
    unsigned int cache_pages = 0;
    unsigned int laundry_pages = 0;
    unsigned int wired_pages = 0;

    ler_valor_sysctl("vm.stats.vm.v_free_count", free_pages);
    ler_valor_sysctl("vm.stats.vm.v_inactive_count", inactive_pages);
    ler_valor_sysctl("vm.stats.vm.v_cache_count", cache_pages);
    ler_valor_sysctl("vm.stats.vm.v_laundry_count", laundry_pages);
    ler_valor_sysctl("vm.stats.vm.v_wire_count", wired_pages);

    constexpr uint64_t bytes_por_mb = 1024ULL * 1024ULL;
    const uint64_t page_size =
        static_cast<uint64_t>(page_size_cache);

    const uint64_t available_bytes =
        (static_cast<uint64_t>(free_pages) +
         inactive_pages) * page_size;

    const uint64_t cache_bytes =
        (static_cast<uint64_t>(cache_pages) +
         laundry_pages) * page_size;

    const uint64_t wired_bytes =
        static_cast<uint64_t>(wired_pages) * page_size;

    status.disponivel_mb = available_bytes / bytes_por_mb;
    status.cache_mb = cache_bytes / bytes_por_mb;
    status.wired_mb = wired_bytes / bytes_por_mb;

    if (status.total_mb >
        status.disponivel_mb + status.cache_mb) {
        status.usada_mb =
            status.total_mb -
            status.disponivel_mb -
            status.cache_mb;
    }

    if (status.total_mb > 0) {
        status.uso_total_percent =
            100.0 * static_cast<double>(status.usada_mb) /
            static_cast<double>(status.total_mb);
    }
#endif

    return status;
}