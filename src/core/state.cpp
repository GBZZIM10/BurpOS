#include "state.hpp"
#include <utility>

StateManager::StateManager()
    : estado_atual(ConsoleState::MAIN_MENU),
      estado_anterior(ConsoleState::BOOT),
      rodando(true),
      overlay_ativo(false),
      indice_menu(0),
      total_itens_menu(4) {
    ultimo_update_hw = std::chrono::steady_clock::now();
}

bool StateManager::esta_rodando() const {
    return rodando;
}

void StateManager::encerrar() {
    estado_atual = ConsoleState::SHUTDOWN;
    rodando = false;
}

void StateManager::mudar_estado(ConsoleState novo_estado) {
    if (novo_estado == ConsoleState::SHUTDOWN) {
        encerrar();
        return;
    }
    estado_anterior = estado_atual;
    estado_atual = novo_estado;
    indice_menu = 0; // Reseta o cursor ao abrir uma nova tela
}

void StateManager::voltar_estado_anterior() {
    if (estado_anterior != ConsoleState::BOOT && estado_atual != ConsoleState::MAIN_MENU) {
        std::swap(estado_atual, estado_anterior);
        indice_menu = 0;
    }
}

ConsoleState StateManager::get_estado() const {
    return estado_atual;
}

void StateManager::configurar_menu(int qtd_itens) {
    total_itens_menu = (qtd_itens > 0) ? qtd_itens : 1;
    if (indice_menu >= total_itens_menu) {
        indice_menu = 0;
    }
}

void StateManager::navegar_cima() {
    indice_menu = (indice_menu - 1 + total_itens_menu) % total_itens_menu;
}

void StateManager::navegar_baixo() {
    indice_menu = (indice_menu + 1) % total_itens_menu;
}

int StateManager::get_indice_menu() const {
    return indice_menu;
}

void StateManager::alternar_overlay() {
    overlay_ativo = !overlay_ativo;
}

bool StateManager::is_overlay_ativo() const {
    return overlay_ativo;
}

bool StateManager::deve_atualizar_hardware(int intervalo_ms) {
    auto agora = std::chrono::steady_clock::now();
    auto decorrido = std::chrono::duration_cast<std::chrono::milliseconds>(agora - ultimo_update_hw).count();
    
    if (decorrido >= intervalo_ms) {
        ultimo_update_hw = agora;
        return true;
    }
    return false;
}
