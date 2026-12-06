#pragma once
#include <string>
#include <chrono>

// Estados possíveis do console BurpOS
enum class ConsoleState {
    BOOT,               // Tela inicial / logo do BurpOS
    MAIN_MENU,          // Menu principal
    GAME_LIBRARY,       // Lista de jogos instalados
    IN_GAME,            // Jogo em execução
    HARDWARE_MONITOR,   // Tela dedicada de CPU, RAM, etc.
    SETTINGS,           // Configurações do sistema
    SHUTDOWN            // Encerra o loop principal
};

// Eventos de entrada abstratos
enum class InputAction {
    NONE,
    UP,
    DOWN,
    LEFT,
    RIGHT,
    CONFIRM,        // Enter / Espaço
    BACK,           // Esc / Backspace
    TOGGLE_OVERLAY, // F1 / Tab / H (HUD de CPU/RAM)
    QUIT,           // Q / Saída
    // Acrescentados para a interface estilo console (valores novos no final)
    OPTIONS,        // Start / Options / Tab
    SQUARE,         // X do controle / Z
    TRIANGLE,       // Y do controle / X
    L1,             // ombro esquerdo / Q-PageUp
    R1,             // ombro direito / PageDown
    GUIDE           // botao Guide (PS) / F2 / Home: Central de Controle
};

class StateManager {
public:
    StateManager();

    // Controle de fluxo principal
    bool esta_rodando() const;
    void encerrar();

    // Troca de telas
    void mudar_estado(ConsoleState novo_estado);
    void voltar_estado_anterior();
    ConsoleState get_estado() const;

    // Controle de navegação de menus
    void configurar_menu(int qtd_itens);
    void navegar_cima();
    void navegar_baixo();
    int get_indice_menu() const;

    // Controle do Overlay de desempenho (CPU/RAM na tela)
    void alternar_overlay();
    bool is_overlay_ativo() const;

    // Temporizador não-bloqueante para leitura de hardware (sysctl)
    bool deve_atualizar_hardware(int intervalo_ms = 1000);

private:
    ConsoleState estado_atual;
    ConsoleState estado_anterior;
    bool rodando;
    bool overlay_ativo;
    int indice_menu;
    int total_itens_menu;
    std::chrono::steady_clock::time_point ultimo_update_hw;
};
