#pragma once
// xml_editor.hpp - Editor XML de DESENVOLVEDOR (Windows e FreeBSD).
//
// Janela arrastavel/redimensionavel desenhada por cima do shell, para editar os
// arquivos de layouts/*.xml com realce de sintaxe, desfazer/refazer, validacao
// (tinyxml2) e gravacao atomica com backup. As telas recarregam sozinhas ao salvar
// (XmlScreen ja faz hot-reload).
//
// COMO DESABILITAR OU REMOVER:
//   * Em execucao : Configuracoes > Sistema > "Modo desenvolvedor" = Desligado,
//                   ou iniciar com --no-editor / BURPOS_NO_EDITOR=1.
//   * Na compilacao: cmake -DBURPOS_ENABLE_EDITOR=OFF  (o codigo nem e compilado).
//   * Removendo   : apague a pasta src/dev/ - o CMake detecta e compila sem editor.
//
// Todo uso no restante do projeto fica entre #ifdef BURPOS_EDITOR.

#include <SDL2/SDL.h>

#include <chrono>
#include <filesystem>
#include <string>
#include <vector>

#include "interface/renderer.hpp"

namespace burpos::dev {

class XmlEditor {
public:
    explicit XmlEditor(Renderer& renderer);
    ~XmlEditor();

    // Liga/desliga o recurso (modo desenvolvedor). Desligado = invisivel e inerte.
    void set_enabled(bool on);
    bool enabled() const { return enabled_; }
    bool is_open() const { return open_; }
    void toggle();

    // Devolve true se o evento foi consumido (teclado inteiro enquanto aberto).
    bool on_event(const SDL_Event& e);
    void update(float dt);
    void draw();

    // Aviso opcional para o usuario (ex.: "XML salvo"). Lido pelo shell.
    std::string take_message();

private:
    struct Pos { int line = 0, col = 0; };
    struct Snapshot { std::vector<std::string> lines; Pos cur, anchor; };
    struct Doc {
        std::string name;
        std::vector<std::string> lines{""};
        Pos cur, anchor;
        bool dirty = false, crlf = false, backed_up = false, valid = true;
        int err_line = -1;
        std::string err_msg;
        int scroll_y = 0, scroll_x = 0;
        std::vector<Snapshot> undo, redo;
        std::filesystem::file_time_type mtime{};
        long long last_edit_ms = 0;
        int last_kind = 0;
    };

    // arquivos
    void refresh_file_list();
    bool open_file(const std::string& name);
    bool load_doc(Doc& d);
    bool save_doc(Doc& d);
    void validate(Doc& d);
    std::filesystem::path path_of(const std::string& name) const;
    Doc* doc() { return cur_ < 0 || cur_ >= static_cast<int>(docs_.size()) ? nullptr : &docs_[static_cast<size_t>(cur_)]; }

    // edicao
    void push_undo(Doc& d, int kind);
    void undo(Doc& d);
    void redo(Doc& d);
    bool has_sel(const Doc& d) const { return d.cur.line != d.anchor.line || d.cur.col != d.anchor.col; }
    void sel_range(const Doc& d, Pos& a, Pos& b) const;
    std::string selection_text(const Doc& d) const;
    void delete_selection(Doc& d);
    void insert_text(Doc& d, const std::string& text);
    void edited(Doc& d);
    void move_cursor(Doc& d, Pos p, bool extend);
    void ensure_visible(Doc& d);
    void handle_key(const SDL_KeyboardEvent& k);
    void select_word(Doc& d);

    // geometria
    struct Rect { float x, y, w, h; };
    bool inside(const Rect& r, float x, float y) const { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }
    Rect title_rect() const { return {x_, y_, w_, kTitleH}; }
    Rect close_rect() const { return {x_ + w_ - 40.f, y_ + 6.f, 28.f, 26.f}; }
    Rect min_rect() const { return {x_ + w_ - 74.f, y_ + 6.f, 28.f, 26.f}; }
    Rect grip_rect() const { return {x_ + w_ - 22.f, y_ + h_ - 22.f, 22.f, 22.f}; }
    Rect side_rect() const { return {x_, y_ + kTitleH + kToolH, kSideW, h_ - kTitleH - kToolH - kStatusH}; }
    Rect code_rect() const { return {x_ + kSideW, y_ + kTitleH + kToolH, w_ - kSideW, h_ - kTitleH - kToolH - kStatusH}; }
    Rect button_rect(int i) const { return {x_ + kSideW + 12.f + static_cast<float>(i) * 104.f, y_ + kTitleH + 5.f, 96.f, 26.f}; }
    Pos hit_test(float mx, float my, const Doc& d) const;
    int visible_lines() const;
    void clamp_window();
    long long now_ms() const;

    static constexpr float kTitleH = 40.f, kToolH = 36.f, kStatusH = 28.f, kSideW = 190.f;
    static constexpr float kFont = 17.f, kLineH = 23.f, kGutter = 58.f;

    Renderer& r_;
    bool enabled_ = false, open_ = false, minimized_ = false;
    float x_ = 150.f, y_ = 90.f, w_ = 1140.f, h_ = 700.f;
    bool dragging_ = false, resizing_ = false, selecting_ = false;
    float drag_dx_ = 0.f, drag_dy_ = 0.f;
    std::vector<std::string> files_;
    std::vector<Doc> docs_;
    int cur_ = -1;
    int side_scroll_ = 0;
    float t_ = 0.f, files_timer_ = 0.f, disk_timer_ = 0.f, validate_timer_ = -1.f;
    std::string status_, message_;
    float status_time_ = 0.f;
    bool status_error_ = false;
    int hover_btn_ = -1;
    std::string clip_cache_;
};

}  // namespace burpos::dev
