#pragma once
#include <string>
#include <cstdint>

struct MemoryStatus {
    std::string hypervisor; 
    uint64_t total_mb;         
    uint64_t usada_mb;         
    uint64_t disponivel_mb;   
    uint64_t cache_mb;         
    uint64_t wired_mb;        
    double uso_total_percent;   
};

class MemoryMonitor {
public:
    MemoryMonitor();
    MemoryStatus atualizar();

private:
    std::string hypervisor_cache;
    int page_size_cache;
    uint64_t total_mb_cache;

    void inicializar_info_estatica();
    std::string ler_string_sysctl(const char* nome);
    
    template <typename T>
    bool ler_valor_sysctl(const char* nome, T& valor);
};
