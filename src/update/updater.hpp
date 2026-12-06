#pragma once

#include <string>

// OTA Stable via GitHub Releases. O repositório pode ser definido em
// BURPOS_GITHUB_REPOSITORY (owner/repo) ou pela variável de ambiente homônima.
enum class UpdateState { NotChecked, NoUpdate, Available, Downloading, Ready, Failed };

struct UpdateInfo {
    UpdateState state = UpdateState::NotChecked;
    std::string version;
    std::string package;
    std::string message;
    std::string release_notes;
    std::string download_url;
    std::string sha256;
    float progress = 0.0f;
};

class UpdateService {
public:
    UpdateInfo check(const std::string& currentVersion);
    UpdateInfo download();
    const UpdateInfo& info() const { return info_; }

private:
    UpdateInfo info_;
};
