#pragma once
#include <string>
#include <vector>
#include <cstdint>

struct CpuStatus {
    std::string modelo;
    std::string hypervisor; 
    int nucleos;
    int frequencia_mhz;
    double uso_total_percent;
    std::vector<double> uso_por_nucleo;
    double temperatura_celsius; 
};

class CpuMonitor {
public:
    CpuMonitor();
    CpuStatus atualizar();

private:
    std::string modelo_cache;
    std::string hypervisor_cache;
    int nucleos_cache = 1;
    std::vector<long> prev_cp_times; 

    void inicializar_info_estatica();
    std::string ler_string_sysctl(const char* nome);

    #ifdef _WIN32
        uint64_t prev_idle_ = 0;
        uint64_t prev_kernel_ = 0;
        uint64_t prev_user_ = 0;
        bool has_previous_sample_ = false;
    #endif
};