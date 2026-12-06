#pragma once
// browser.hpp - navegador embutido do BurpOS: abre o navegador do sistema em modo
// quiosque (tela cheia) com perfil proprio, e normaliza o que o usuario digita.
// Windows: Edge ou Chrome. FreeBSD: Chromium, Chrome ou Firefox (dependencia da imagem).

#include <string>
#include <vector>

namespace burpos::browser {

struct Launch {
    std::string exec;
    std::vector<std::string> args;
};

// Endereco ou termo de busca -> URL http(s) segura. Vazio = rejeitado (ex.: file://).
std::string normalize_url(const std::string& text);

// Monta o comando para abrir a URL. Falso (e error preenchido) se nao houver navegador.
bool build_launch(const std::string& url, Launch& out, std::string& error);

// Implementado por plataforma (system/platform/browser_*.cpp).
// kind: "edge", "chrome", "chromium" ou "firefox". Vazio se nada foi encontrado.
std::string find_executable(std::string& kind);

}  // namespace burpos::browser
