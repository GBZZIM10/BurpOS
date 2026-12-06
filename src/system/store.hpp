#pragma once
// store.hpp - catalogo local da BTStore.
//   store/<id>/store.ini   name, description, version, category, size, cover, art
//   store/<id>/package/    conteudo copiado para common/games/<id> ao instalar
// A copia roda em thread propria; progress() alimenta a barra de download.

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "system/library.hpp"

struct StoreItem {
    std::string id, name, description, version, category, cover, art, package;
    long long size = 0;     // bytes (calculado do pacote)
    bool installed = false;
    bool update = false;    // versao do catalogo mais nova que a instalada
};

class StoreCatalog {
public:
    explicit StoreCatalog(std::string root = ".");
    ~StoreCatalog();
    StoreCatalog(const StoreCatalog&) = delete;
    StoreCatalog& operator=(const StoreCatalog&) = delete;

    void reload(const Library& library);
    const std::vector<StoreItem>& items() const { return items_; }

    bool install(const std::string& id, std::string& error);
    bool busy() const { return running_.load(); }
    const std::string& current_id() const { return current_; }
    float progress() const;  // 0..1 da instalacao atual

    // Chame todo frame. Verdadeiro uma vez quando uma instalacao termina.
    bool poll_finished(std::string& id, bool& ok, std::string& error);

private:
    std::string root_;
    std::vector<StoreItem> items_;
    std::thread worker_;
    std::atomic<bool> running_{false}, done_{false};
    std::atomic<int> copied_{0}, total_{0};
    std::mutex mutex_;
    std::string current_, result_error_;
    bool result_ok_ = false;
};
