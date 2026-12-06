#include <argon2.h>

#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>

#include <unistd.h>
#include <pwd.h>
#include <grp.h>
#include <fcntl.h>

#include <cerrno>
#include <cstring>
#include <iostream>
#include <string>
#include <fstream>
#include <vector>

namespace {

constexpr const char* SOCKET_PATH =
    "/var/run/burpos-admin.sock";

constexpr const char* CREDENTIAL_FILE =
    "/var/db/burpos/admin/credential";

constexpr size_t MAX_PASSWORD_SIZE = 128;

bool ReadCredential(std::string& hash) {
    struct stat info {};

    if (lstat(CREDENTIAL_FILE, &info) != 0 ||
        !S_ISREG(info.st_mode) ||
        info.st_uid != 0 ||
        info.st_gid != 0 ||
        (info.st_mode & 0777) != 0600 ||
        info.st_nlink != 1) {
        return false;
    }

    std::ifstream file(CREDENTIAL_FILE);

    if (!file.is_open()) {
        return false;
    }

    std::string extra;

    if (!std::getline(file, hash) ||
        std::getline(file, extra)) {
        return false;
    }

    return !hash.empty() && hash.size() <= 512;
}

bool Authenticate(const std::string& password) {
    if (password.empty() ||
        password.size() > MAX_PASSWORD_SIZE) {
        return false;
    }

    std::string hash;

    if (!ReadCredential(hash)) {
        return false;
    }

    return argon2id_verify(
        hash.c_str(),
        password.data(),
        password.size()
    ) == ARGON2_OK;
}

bool ReceivePassword(int client, std::string& password) {
    uint32_t size = 0;

    ssize_t received = recv(client, &size, sizeof(size), MSG_WAITALL);

    if (received != static_cast<ssize_t>(sizeof(size)) ||
        size == 0 || size > MAX_PASSWORD_SIZE) {
        return false;
    }

    password.resize(size);

    received = recv(
        client,
        password.data(),
        size,
        MSG_WAITALL
    );

    return received == static_cast<ssize_t>(size);
}

bool SendResult(int client, bool success) {
    const char result = success ? 1 : 0;
    return send(client, &result, 1, 0) == 1;
}

bool PrepareSocketPath() {
    struct stat info {};

    if (lstat(SOCKET_PATH, &info) == 0) {
        if (!S_ISSOCK(info.st_mode) || info.st_uid != 0) {
            return false;
        }

        if (unlink(SOCKET_PATH) != 0) {
            return false;
        }
    } else if (errno != ENOENT) {
        return false;
    }

    return true;
}

}

int main() {
    if (geteuid() != 0) {
        std::cerr << "Execute como root.\n";
        return 1;
    }

    struct passwd* user = getpwnam("Gabriel");
    struct group* group = getgrnam("wheel");

    if (!user || !group || !PrepareSocketPath()) {
        std::cerr << "Falha ao preparar helper.\n";
        return 1;
    }

    int server = socket(AF_UNIX, SOCK_STREAM, 0);

    if (server < 0) {
        return 1;
    }

    sockaddr_un address {};
    address.sun_family = AF_UNIX;

    std::strncpy(
        address.sun_path,
        SOCKET_PATH,
        sizeof(address.sun_path) - 1
    );

    if (bind(
        server,
        reinterpret_cast<sockaddr*>(&address),
        sizeof(address)
    ) != 0) {
        close(server);
        return 1;
    }

    if (chown(SOCKET_PATH, 0, group->gr_gid) != 0 ||
        chmod(SOCKET_PATH, 0660) != 0 ||
        listen(server, 5) != 0) {
        close(server);
        unlink(SOCKET_PATH);
        return 1;
    }

    std::cout << "BurpOS Admin Helper iniciado.\n";

    while (true) {
        int client = accept(server, nullptr, nullptr);

        if (client < 0) {
            if (errno == EINTR) {
                continue;
            }
            break;
        }

        uid_t peer_uid = static_cast<uid_t>(-1);
        gid_t peer_gid = static_cast<gid_t>(-1);

        bool authorized_peer =
            getpeereid(client, &peer_uid, &peer_gid) == 0 &&
            peer_uid == user->pw_uid;

        std::string password;
        bool authenticated =
            authorized_peer &&
            ReceivePassword(client, password) &&
            Authenticate(password);

        if (!password.empty()) {
            explicit_bzero(password.data(), password.size());
        }

        SendResult(client, authenticated);
        close(client);
    }

    close(server);
    unlink(SOCKET_PATH);
    return 1;
}
