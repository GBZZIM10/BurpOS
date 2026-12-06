#pragma once

#include <string>
#include <vector>

#ifdef _WIN32
    #include <cstdint>
#else
    #include <sys/types.h>
#endif

class GameProcess {
public:
    ~GameProcess() { stop(); }

    // args: argumentos opcionais (nunca passam por shell).
    bool start(const std::string& exec, const std::string& dir,
               const std::vector<std::string>& args = {});
    bool running();
    void stop();

private:
#ifdef _WIN32
    void* process_handle_ = nullptr;
    void* job_handle_ = nullptr;
#else
    pid_t pid_ = -1;
#endif
};