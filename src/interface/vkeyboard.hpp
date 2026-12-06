#pragma once
// vkeyboard.hpp - teclado virtual para console.
// Navegacao: setas/WASD. Enter = botao X do console. Backspace/Esc = apagar
// (com o campo vazio, cancela).

#include <algorithm>
#include <cctype>
#include <string>

#include "core/input.hpp"
#include "renderer.hpp"
#include "ui.hpp"

class VKeyboard {
public:
    enum class Result { Editing, Done, Cancelled };

    void open(const std::string& title, const std::string& initial = "", size_t max_len = 16) {
        title_ = title;
        text_ = initial;
        max_ = max_len;
        shift_ = text_.empty();  // primeira letra maiuscula
        row_ = 1;
        col_ = 0;
        active_ = true;
    }

    bool active() const { return active_; }
    const std::string& text() const { return text_; }
    void update(float dt) { t_ += dt; }

    Result handle(InputAction a) {
        switch (a) {
            case InputAction::UP: move_row(-1); break;
            case InputAction::DOWN: move_row(+1); break;
            case InputAction::LEFT: col_ = (col_ + row_len(row_) - 1) % row_len(row_); break;
            case InputAction::RIGHT: col_ = (col_ + 1) % row_len(row_); break;
            case InputAction::CONFIRM: return press();
            case InputAction::BACK:
                if (text_.empty()) {
                    active_ = false;
                    return Result::Cancelled;
                }
                pop_char();
                break;
            default: break;
        }
        return Result::Editing;
    }

    void draw(Renderer& r) {
        using namespace ui;
        const Color accent{90, 170, 255, 255};
        const Color dim{170, 180, 205, 255};
        const float W = r.width(), H = r.height();

        r.rect(0, 0, W, H, Color{0, 0, 0, 150});

        const float pw = 1200, ph = 800, px = (W - pw) / 2, py = (H - ph) / 2;
        r.shadow(px, py, pw, ph, 36, 50, Color{0, 0, 0, 255}, 14);
        r.glass(px, py, pw, ph, 36, Color{20, 26, 50, 150}, 1.f, true);
        r.text(title_, 34, dim, px + 60, py + 52, Anchor::ML, true);

        // campo de texto
        const float fx = px + 60, fy = py + 90, fw = pw - 120, fh = 90;
        r.rrect(fx, fy, fw, fh, 18, Color{0, 0, 0, 110});
        r.rrect_outline(fx, fy, fw, fh, 18, 2.f, fade(accent, 0.8f));
        r.text(text_, 44, Color{240, 244, 255, 255}, fx + 28, fy + fh / 2, Anchor::ML);
        if (std::fmod(t_, 1.f) < 0.55f) {
            float tw = r.text_width(text_, 44);
            r.rect(fx + 32 + tw, fy + fh / 2 - 26, 3, 52, accent);
        }
        r.text(std::to_string(text_.size()) + "/" + std::to_string(max_), 26, dim, fx + fw - 24, fy + fh / 2,
               Anchor::MR);

        // teclas
        const float kw = 96, kh = 86, gap = 12;
        const float y0 = fy + fh + 40;
        for (int row = 0; row < kRows; ++row) {
            const float ry = y0 + row * (kh + gap);
            if (row < 4) {
                const int n = row_len(row);
                const float rw = n * kw + (n - 1) * gap;
                float x = px + (pw - rw) / 2;
                for (int c = 0; c < n; ++c, x += kw + gap) {
                    char ch = kLetters[row][c];
                    if (shift_) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
                    key(r, x, ry, kw, kh, std::string(1, ch), row == row_ && c == col_);
                }
            } else {
                const float widths[4] = {200, 400, 240, 176};
                const std::string labels[4] = {shift_ ? "ABC" : "abc", "Espaço", "Apagar", "Confirmar"};
                float rw = gap * 3;
                for (float w : widths) rw += w;
                float x = px + (pw - rw) / 2;
                for (int c = 0; c < 4; ++c) {
                    key(r, x, ry, widths[c], kh, labels[c], row_ == 4 && c == col_);
                    x += widths[c] + gap;
                }
            }
        }
        r.text("Setas: mover    Enter: digitar    Voltar: apagar (vazio cancela)", 24, dim, W / 2, py + ph - 30,
               Anchor::MC);
    }

private:
    static constexpr int kRows = 5;
    static constexpr const char* kLetters[4] = {"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm./-"};

    static int row_len(int row) {
        static const int n[kRows] = {10, 10, 9, 10, 4};
        return n[row];
    }

    void move_row(int d) {
        int old_len = row_len(row_);
        row_ = (row_ + d + kRows) % kRows;
        int new_len = row_len(row_);
        if (old_len > 1) {
            float f = static_cast<float>(col_) / static_cast<float>(old_len - 1);
            col_ = static_cast<int>(f * (new_len - 1) + 0.5f);
        }
        col_ = std::clamp(col_, 0, new_len - 1);
    }

    void pop_char() {
        // remove um caractere UTF-8 inteiro
        while (!text_.empty() && (static_cast<unsigned char>(text_.back()) & 0xC0) == 0x80) text_.pop_back();
        if (!text_.empty()) text_.pop_back();
    }

    Result press() {
        if (row_ < 4) {
            if (text_.size() < max_) {
                char ch = kLetters[row_][col_];
                if (shift_) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
                text_.push_back(ch);
                shift_ = false;
            }
            return Result::Editing;
        }
        switch (col_) {
            case 0: shift_ = !shift_; break;
            case 1:
                if (text_.size() < max_) text_.push_back(' ');
                break;
            case 2: pop_char(); break;
            case 3: {
                size_t b = text_.find_first_not_of(' ');
                size_t e = text_.find_last_not_of(' ');
                if (b == std::string::npos) return Result::Editing;  // vazio
                text_ = text_.substr(b, e - b + 1);
                active_ = false;
                return Result::Done;
            }
        }
        return Result::Editing;
    }

    static void key(Renderer& r, float x, float y, float w, float h, const std::string& label, bool sel) {
        using namespace ui;
        if (sel) {
            r.glow(x + w / 2, y + h / 2, w * 1.2f, Color{90, 170, 255, 110});
            r.rrect(x, y, w, h, 18, Color{90, 170, 255, 255});
            r.text(label, 38, Color{10, 16, 36, 255}, x + w / 2, y + h / 2, Anchor::MC, true);
        } else {
            r.rrect(x, y, w, h, 18, Color{255, 255, 255, 26});
            r.rrect_outline(x, y, w, h, 18, 1.2f, Color{255, 255, 255, 40});
            r.text(label, 38, Color{225, 232, 250, 255}, x + w / 2, y + h / 2, Anchor::MC);
        }
    }

    bool active_ = false;
    bool shift_ = true;
    int row_ = 1, col_ = 0;
    size_t max_ = 16;
    float t_ = 0.f;
    std::string title_, text_;
};