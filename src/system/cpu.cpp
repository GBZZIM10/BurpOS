#include "cpu.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstdint>
#include <vector>

#ifdef _WIN32
    #define WIN32_LEAN_AND_MEAN
    #include <windows.h>
#else
    #include <sys/types.h>
    #include <sys/sysctl.h>
    #include <sys/dkstat.h>
#endif

CpuMonitor::CpuMonitor() {
    nucleos_cache = 1;
    inicializar_info_estatica();

#ifndef _WIN32
    prev_cp_times.resize(
        static_cast<size_t>(nucleos_cache) * CPUSTATES, 0
    );
#else
    prev_idle_ = 0;
    prev_kernel_ = 0;
    prev_user_ = 0;
    has_previous_sample_ = false;
#endif

    atualizar();
}

std::string CpuMonitor::ler_string_sysctl(const char* nome) {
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

    if (sysctlbyname(nome, buffer.data(), &tamanho, nullptr, 0) == 0) {
        return std::string(buffer.data());
    }

    return "Desconhecido";
#endif
}

void CpuMonitor::inicializar_info_estatica() {
#ifdef _WIN32
    SYSTEM_INFO info{};
    GetNativeSystemInfo(&info);

    nucleos_cache = static_cast<int>(info.dwNumberOfProcessors);
    if (nucleos_cache < 1) nucleos_cache = 1;

    const char* model = std::getenv("PROCESSOR_IDENTIFIER");
    modelo_cache = (model && *model) ? model : "CPU Windows";

    hypervisor_cache = "Windows";
#else
    modelo_cache = ler_string_sysctl("hw.model");

    const std::string vm_guest = ler_string_sysctl("kern.vm_guest");

    if (vm_guest == "vbox") {
        hypervisor_cache = "VirtualBox (VM)";
    } else if (vm_guest == "none" || vm_guest == "Desconhecido") {
        hypervisor_cache = "Hardware Real";
    } else {
        hypervisor_cache = "VM (" + vm_guest + ")";
    }

    size_t tamanho = sizeof(int);

    if (sysctlbyname("hw.ncpu", &nucleos_cache, &tamanho,
                     nullptr, 0) != 0 || nucleos_cache < 1) {
        nucleos_cache = 1;
    }
#endif
}

CpuStatus CpuMonitor::atualizar() {
    CpuStatus status{};

    status.modelo = modelo_cache;
    status.hypervisor = hypervisor_cache;
    status.nucleos = nucleos_cache;
    status.frequencia_mhz = 0;
    status.uso_total_percent = 0.0;
    status.temperatura_celsius = -1.0;

#ifdef _WIN32
    FILETIME idle_time{}, kernel_time{}, user_time{};

    if (GetSystemTimes(&idle_time, &kernel_time, &user_time)) {
        auto to_u64 = [](const FILETIME& ft) -> uint64_t {
            ULARGE_INTEGER value{};
            value.LowPart = ft.dwLowDateTime;
            value.HighPart = ft.dwHighDateTime;
            return value.QuadPart;
        };

        const uint64_t idle = to_u64(idle_time);
        const uint64_t kernel = to_u64(kernel_time);
        const uint64_t user = to_u64(user_time);

        if (has_previous_sample_) {
            const uint64_t idle_diff = idle - prev_idle_;
            const uint64_t kernel_diff = kernel - prev_kernel_;
            const uint64_t user_diff = user - prev_user_;

            const uint64_t total_diff = kernel_diff + user_diff;

            if (total_diff > 0) {
                const double busy =
                    100.0 * (1.0 -
                    static_cast<double>(idle_diff) / total_diff);

                status.uso_total_percent =
                    std::clamp(busy, 0.0, 100.0);
            }
        }

        prev_idle_ = idle;
        prev_kernel_ = kernel;
        prev_user_ = user;
        has_previous_sample_ = true;
    }

    status.uso_por_nucleo.assign(
        static_cast<size_t>(nucleos_cache),
        status.uso_total_percent
    );

#else
    int freq = 0;
    size_t tamanho_int = sizeof(int);

    if (sysctlbyname("dev.cpu.0.freq", &freq,
                     &tamanho_int, nullptr, 0) == 0) {
        status.frequencia_mhz = freq;
    }

    const size_t total_states =
        static_cast<size_t>(nucleos_cache) * CPUSTATES;

    std::vector<long> current(total_states, 0);
    size_t tamanho_times = total_states * sizeof(long);

    if (sysctlbyname("kern.cp_times", current.data(),
                     &tamanho_times, nullptr, 0) == 0) {
        double soma_uso = 0.0;

        for (int core = 0; core < nucleos_cache; ++core) {
            const size_t offset =
                static_cast<size_t>(core) * CPUSTATES;

            long total_diff = 0;
            const long idle_diff =
                current[offset + CP_IDLE] -
                prev_cp_times[offset + CP_IDLE];

            for (int state = 0; state < CPUSTATES; ++state) {
                const long diff =
                    current[offset + state] -
                    prev_cp_times[offset + state];

                total_diff += diff;
                prev_cp_times[offset + state] =
                    current[offset + state];
            }

            double usage = 0.0;

            if (total_diff > 0) {
                usage = 100.0 *
                    static_cast<double>(total_diff - idle_diff) /
                    static_cast<double>(total_diff);
            }

            usage = std::clamp(usage, 0.0, 100.0);
            status.uso_por_nucleo.push_back(usage);
            soma_uso += usage;
        }

        if (nucleos_cache > 0) {
            status.uso_total_percent = soma_uso / nucleos_cache;
        }
    }

    int temperature = 0;
    tamanho_int = sizeof(int);

    if (sysctlbyname("dev.cpu.0.temperature", &temperature,
                     &tamanho_int, nullptr, 0) == 0) {
        status.temperatura_celsius =
            (temperature - 2731.5) / 10.0;
    }
#endif

    return status;
}