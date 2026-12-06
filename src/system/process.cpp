#include "system/process.hpp"

#include <cerrno>
#include <string>

#ifdef _WIN32

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <filesystem>
#include <vector>

namespace {

bool utf8_to_wide(const std::string& input, std::wstring& output) {
    if (input.empty()) {
        output.clear();
        return true;
    }

    const int size = MultiByteToWideChar(
        CP_UTF8, MB_ERR_INVALID_CHARS,
        input.c_str(), -1, nullptr, 0
    );

    if (size <= 0) return false;

    std::vector<wchar_t> buffer(static_cast<size_t>(size));

    if (MultiByteToWideChar(
        CP_UTF8, MB_ERR_INVALID_CHARS,
        input.c_str(), -1, buffer.data(), size
    ) <= 0) {
        return false;
    }

    output.assign(buffer.data());
    return true;
}

void close_handle(HANDLE& handle) {
    if (handle && handle != INVALID_HANDLE_VALUE) {
        CloseHandle(handle);
        handle = nullptr;
    }
}

}

bool GameProcess::start(
    const std::string& exec,
    const std::string& dir,
    const std::vector<std::string>& args
) {
    if (running() || exec.empty()) return false;

    std::wstring executable;
    std::wstring working_directory;

    if (!utf8_to_wide(exec, executable) ||
        !utf8_to_wide(dir, working_directory)) {
        return false;
    }

    std::filesystem::path executable_path(executable);
    std::filesystem::path working_path(working_directory);

    if (!executable_path.is_absolute()) {
        executable_path = working_path / executable_path;
    }

    executable_path = executable_path.lexically_normal();

    const std::wstring full_executable =
        executable_path.wstring();

    std::wstring command_line =
        L"\"" + full_executable + L"\"";

    // Cada argumento entre aspas, escapando \ antes de " e as proprias aspas.
    for (const std::string& arg : args) {
        std::wstring wide;
        if (!utf8_to_wide(arg, wide)) return false;
        command_line += L" \"";
        size_t backslashes = 0;
        for (wchar_t ch : wide) {
            if (ch == L'\\') {
                ++backslashes;
                command_line += ch;
            } else if (ch == L'"') {
                command_line.append(backslashes + 1, L'\\');
                command_line += L'"';
                backslashes = 0;
            } else {
                backslashes = 0;
                command_line += ch;
            }
        }
        command_line.append(backslashes, L'\\');
        command_line += L'"';
    }

    std::vector<wchar_t> mutable_command(
        command_line.begin(), command_line.end()
    );
    mutable_command.push_back(L'\0');

    HANDLE job = CreateJobObjectW(nullptr, nullptr);

    if (job) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};

        limits.BasicLimitInformation.LimitFlags =
            JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;

        if (!SetInformationJobObject(
            job,
            JobObjectExtendedLimitInformation,
            &limits,
            sizeof(limits)
        )) {
            close_handle(job);
        }
    }

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);

    PROCESS_INFORMATION process{};

    const BOOL created = CreateProcessW(
        full_executable.c_str(),
        mutable_command.data(),
        nullptr,
        nullptr,
        FALSE,
        CREATE_NEW_PROCESS_GROUP,
        nullptr,
        working_directory.empty()
            ? nullptr
            : working_directory.c_str(),
        &startup,
        &process
    );

    if (!created) {
        close_handle(job);
        return false;
    }

    CloseHandle(process.hThread);

    if (job && !AssignProcessToJobObject(job, process.hProcess)) {
        close_handle(job);
    }

    process_handle_ = process.hProcess;
    job_handle_ = job;

    return true;
}

bool GameProcess::running() {
    HANDLE process = static_cast<HANDLE>(process_handle_);

    if (!process) return false;

    const DWORD result = WaitForSingleObject(process, 0);

    if (result == WAIT_TIMEOUT) {
        return true;
    }

    close_handle(process);
    process_handle_ = nullptr;

    HANDLE job = static_cast<HANDLE>(job_handle_);
    close_handle(job);
    job_handle_ = nullptr;

    return false;
}

void GameProcess::stop() {
    HANDLE process = static_cast<HANDLE>(process_handle_);

    if (!process) return;

    HANDLE job = static_cast<HANDLE>(job_handle_);

    if (job) {
        TerminateJobObject(job, 0);
    } else {
        TerminateProcess(process, 0);
    }

    WaitForSingleObject(process, 3000);

    if (WaitForSingleObject(process, 0) == WAIT_TIMEOUT) {
        TerminateProcess(process, 0);
        WaitForSingleObject(process, 2000);
    }

    close_handle(process);
    close_handle(job);

    process_handle_ = nullptr;
    job_handle_ = nullptr;
}

#else

#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

bool GameProcess::start(
    const std::string& exec,
    const std::string& dir,
    const std::vector<std::string>& args
) {
    if (running() || exec.empty() ||
        access(exec.c_str(), X_OK) != 0) {
        return false;
    }

    int fd[2];

    if (pipe(fd) != 0) return false;

    fcntl(fd[1], F_SETFD, FD_CLOEXEC);

    const pid_t child = fork();

    if (child == 0) {
        close(fd[0]);
        setpgid(0, 0);

        if (chdir(dir.c_str()) == 0) {
            std::vector<char*> argv;
            argv.push_back(const_cast<char*>(exec.c_str()));
            for (const std::string& a : args) argv.push_back(const_cast<char*>(a.c_str()));
            argv.push_back(nullptr);
            execv(exec.c_str(), argv.data());
        }

        const char fail = 1;
        (void)!write(fd[1], &fail, 1);
        _exit(127);
    }

    close(fd[1]);

    if (child < 0) {
        close(fd[0]);
        return false;
    }

    setpgid(child, child);

    char fail = 0;
    const bool failed = read(fd[0], &fail, 1) == 1;

    close(fd[0]);

    if (failed) {
        waitpid(child, nullptr, 0);
        return false;
    }

    pid_ = child;
    return true;
}

bool GameProcess::running() {
    if (pid_ <= 0) return false;

    const pid_t result = waitpid(pid_, nullptr, WNOHANG);

    if (result == 0) return true;

    pid_ = -1;
    return false;
}

void GameProcess::stop() {
    if (!running()) return;

    kill(-pid_, SIGTERM);

    for (int i = 0; i < 100 && running(); ++i) {
        usleep(10000);
    }

    if (pid_ > 0) {
        kill(-pid_, SIGKILL);

        while (waitpid(pid_, nullptr, 0) < 0 &&
               errno == EINTR) {
        }

        pid_ = -1;
    }
}

#endif