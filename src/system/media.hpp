#pragma once
// media.hpp - biblioteca de MIDIA, totalmente separada de Library (jogos/apps).
// Estrutura em disco:
//   media/<id>/media.ini   name, description, category, exec, cover, art
//   media/<categoria>/...  arquivos (imagens, videos, musicas, capturas)

#include <string>
#include <vector>

#include "system/library.hpp"

struct MediaFile {
    std::string title;
    std::string path;
    std::string category;  // music, video, gallery, screenshots, recordings
    bool is_image = false;
};

class MediaManager {
public:
    explicit MediaManager(std::string root = ".");
    void reload();

    // Atalhos de midia (streaming, players...) no formato LibraryEntry para
    // reaproveitar o carrossel da home. Nunca contem jogos nem aplicativos.
    const std::vector<LibraryEntry>& entries() const { return entries_; }
    const std::vector<MediaFile>& files() const { return files_; }

    static const std::vector<std::string>& categories();

private:
    std::string root_;
    std::vector<LibraryEntry> entries_;
    std::vector<MediaFile> files_;
};
