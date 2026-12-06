#include "dev/xml_editor.hpp"

#include <tinyxml2.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>
#include <fstream>
#include <sstream>
#include <system_error>

#include "core/paths.hpp"

namespace fs = std::filesystem;
using ui::Anchor;
using ui::Color;

namespace burpos::dev {

namespace {

constexpr const char* kLayoutDir = "layouts";
constexpr size_t kMaxFileBytes = 1024 * 1024;
constexpr size_t kMaxUndo = 120;

// Paleta do editor (tema escuro, destaque azul PS5)
const Color kBody{18, 22, 31, 248};
const Color kTitle{26, 32, 46, 255};
const Color kPanel{14, 18, 26, 255};
const Color kSide{21, 26, 37, 255};
const Color kLine{255, 255, 255, 22};
const Color kText{224, 230, 242, 255};
const Color kDim{128, 140, 165, 255};
const Color kAccent{70, 150, 255, 255};
const Color kOk{90, 220, 140, 255};
const Color kBad{255, 100, 112, 255};
const Color kSel{70, 130, 230, 110};

const Color kTagC{110, 175, 255, 255};
const Color kAttrC{255, 190, 120, 255};
const Color kStrC{140, 215, 150, 255};
const Color kPunctC{150, 160, 185, 255};
const Color kCommentC{105, 118, 140, 255};
const Color kBindC{200, 150, 255, 255};
const Color kThemeC{255, 140, 170, 255};

bool is_cont(unsigned char c) { return (c & 0xC0) == 0x80; }
int next_pos(const std::string& s, int p) {
    if (p >= static_cast<int>(s.size())) return p;
    ++p;
    while (p < static_cast<int>(s.size()) && is_cont(static_cast<unsigned char>(s[static_cast<size_t>(p)]))) ++p;
    return p;
}
int prev_pos(const std::string& s, int p) {
    if (p <= 0) return 0;
    --p;
    while (p > 0 && is_cont(static_cast<unsigned char>(s[static_cast<size_t>(p)]))) --p;
    return p;
}
int cols_to(const std::string& s, int p) {
    int n = 0;
    for (int i = 0; i < p && i < static_cast<int>(s.size()); ++i)
        if (!is_cont(static_cast<unsigned char>(s[static_cast<size_t>(i)]))) ++n;
    return n;
}
int pos_from_col(const std::string& s, int col) {
    int n = 0, i = 0;
    while (i < static_cast<int>(s.size()) && n < col) { i = next_pos(s, i); ++n; }
    return i;
}
bool is_word(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-' || c == '.' || c == ':' || (static_cast<unsigned char>(c) & 0x80); }
bool is_name(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-' || c == '.' || c == ':'; }

// ---- realce de sintaxe XML (estado carregado entre linhas) ----
enum St { S_TEXT = 0, S_COMMENT, S_TAGNAME, S_TAG, S_DQ, S_SQ };
struct Tok { int b, e; Color c; };

void emit(std::vector<Tok>& out, int b, int e, Color c) { if (e > b) out.push_back({b, e, c}); }

// Colore o miolo de uma string: {binding} e $tema destacados.
void string_run(const std::string& s, int b, int e, std::vector<Tok>& out) {
    int i = b, run = b;
    while (i < e) {
        if (s[static_cast<size_t>(i)] == '{') {
            const size_t close = s.find('}', static_cast<size_t>(i));
            if (close != std::string::npos && static_cast<int>(close) < e) {
                emit(out, run, i, kStrC);
                emit(out, i, static_cast<int>(close) + 1, kBindC);
                i = run = static_cast<int>(close) + 1;
                continue;
            }
        } else if (s[static_cast<size_t>(i)] == '$') {
            int j = i + 1;
            while (j < e && (is_name(s[static_cast<size_t>(j)]))) ++j;
            if (j > i + 1) {
                emit(out, run, i, kStrC);
                emit(out, i, j, kThemeC);
                i = run = j;
                continue;
            }
        }
        ++i;
    }
    emit(out, run, e, kStrC);
}

void tokenize(const std::string& s, int& st, std::vector<Tok>& out) {
    const int n = static_cast<int>(s.size());
    int i = 0;
    while (i < n) {
        switch (st) {
            case S_COMMENT: {
                const size_t f = s.find("-->", static_cast<size_t>(i));
                if (f == std::string::npos) { emit(out, i, n, kCommentC); i = n; }
                else { emit(out, i, static_cast<int>(f) + 3, kCommentC); i = static_cast<int>(f) + 3; st = S_TEXT; }
                break;
            }
            case S_TEXT: {
                const size_t f = s.find('<', static_cast<size_t>(i));
                if (f == std::string::npos) { emit(out, i, n, kText); i = n; break; }
                emit(out, i, static_cast<int>(f), kText);
                i = static_cast<int>(f);
                if (s.compare(static_cast<size_t>(i), 4, "<!--") == 0) { emit(out, i, i + 4, kCommentC); i += 4; st = S_COMMENT; }
                else {
                    int j = i + 1;
                    if (j < n && (s[static_cast<size_t>(j)] == '/' || s[static_cast<size_t>(j)] == '?' || s[static_cast<size_t>(j)] == '!')) ++j;
                    emit(out, i, j, kPunctC);
                    i = j;
                    st = S_TAGNAME;
                }
                break;
            }
            case S_TAGNAME: {
                int j = i;
                while (j < n && is_name(s[static_cast<size_t>(j)])) ++j;
                emit(out, i, j, kTagC);
                i = j;
                st = S_TAG;
                break;
            }
            case S_TAG: {
                const char c = s[static_cast<size_t>(i)];
                if (c == '>' ) { emit(out, i, i + 1, kPunctC); ++i; st = S_TEXT; }
                else if ((c == '/' || c == '?') && i + 1 < n && s[static_cast<size_t>(i) + 1] == '>') { emit(out, i, i + 2, kPunctC); i += 2; st = S_TEXT; }
                else if (c == '"') { emit(out, i, i + 1, kStrC); ++i; st = S_DQ; }
                else if (c == '\'') { emit(out, i, i + 1, kStrC); ++i; st = S_SQ; }
                else if (c == '=') { emit(out, i, i + 1, kPunctC); ++i; }
                else if (is_name(c)) { int j = i; while (j < n && is_name(s[static_cast<size_t>(j)])) ++j; emit(out, i, j, kAttrC); i = j; }
                else { emit(out, i, i + 1, kText); ++i; }
                break;
            }
            case S_DQ:
            case S_SQ: {
                const char q = st == S_DQ ? '"' : '\'';
                const size_t f = s.find(q, static_cast<size_t>(i));
                if (f == std::string::npos) { string_run(s, i, n, out); i = n; }
                else { string_run(s, i, static_cast<int>(f), out); emit(out, static_cast<int>(f), static_cast<int>(f) + 1, kStrC); i = static_cast<int>(f) + 1; st = S_TAG; }
                break;
            }
            default: ++i; break;
        }
    }
    // Quebra de linha dentro de tag/string continua o estado; fora disso o texto recomeca.
}

std::vector<int> compute_states(const std::vector<std::string>& lines) {
    std::vector<int> states(lines.size() + 1, S_TEXT);
    int st = S_TEXT;
    std::vector<Tok> scratch;
    for (size_t i = 0; i < lines.size(); ++i) {
        states[i] = st;
        scratch.clear();
        tokenize(lines[i], st, scratch);
        if (st == S_TAGNAME) st = S_TAG;
    }
    states[lines.size()] = st;
    return states;
}

std::string join(const std::vector<std::string>& lines, bool crlf) {
    std::string out;
    for (size_t i = 0; i < lines.size(); ++i) {
        out += lines[i];
        if (i + 1 < lines.size()) out += crlf ? "\r\n" : "\n";
    }
    return out;
}

}  // namespace

// ---------------------------------------------------------------- vida ----

XmlEditor::XmlEditor(Renderer& renderer) : r_(renderer) {}

XmlEditor::~XmlEditor() {
    if (open_) SDL_StopTextInput();
}

long long XmlEditor::now_ms() const {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch()).count();
}

void XmlEditor::set_enabled(bool on) {
    if (enabled_ == on) return;
    enabled_ = on;
    if (!on && open_) toggle();
}

void XmlEditor::toggle() {
    if (!enabled_) return;
    open_ = !open_;
    if (open_) {
        SDL_StartTextInput();
        r_.set_cursor_visible(true);
        refresh_file_list();
        if (cur_ < 0 && !files_.empty()) open_file(files_.front());
        minimized_ = false;
    } else {
        SDL_StopTextInput();
        r_.set_cursor_visible(false);
        dragging_ = resizing_ = selecting_ = false;
    }
}

std::string XmlEditor::take_message() {
    std::string m;
    m.swap(message_);
    return m;
}

// ------------------------------------------------------------- arquivos ----

fs::path XmlEditor::path_of(const std::string& name) const { return fs::path(kLayoutDir) / name; }

void XmlEditor::refresh_file_list() {
    std::vector<std::string> found;
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(kLayoutDir, ec)) {
        if (ec) break;
        if (!e.is_regular_file(ec)) continue;
        const std::string name = e.path().filename().string();
        if (e.path().extension() == ".xml" && name.find_first_of("/\\") == std::string::npos) found.push_back(name);
    }
    std::sort(found.begin(), found.end());
    files_ = std::move(found);
}

bool XmlEditor::load_doc(Doc& d) {
    const fs::path p = path_of(d.name);
    std::error_code ec;
    const auto size = fs::file_size(p, ec);
    if (ec || size > kMaxFileBytes) {
        status_ = "Arquivo grande demais ou ilegivel: " + d.name;
        status_error_ = true;
        status_time_ = 5.f;
        return false;
    }
    std::ifstream in(p, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    std::string raw = ss.str();
    if (raw.size() >= 3 && static_cast<unsigned char>(raw[0]) == 0xEF) raw.erase(0, 3);  // BOM
    d.crlf = raw.find("\r\n") != std::string::npos;
    d.lines.clear();
    std::string line;
    for (size_t i = 0; i <= raw.size(); ++i) {
        if (i == raw.size() || raw[i] == '\n') {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            // Tabulacao vira 2 espacos para manter colunas previsiveis.
            std::string fixed;
            for (char c : line) { if (c == '\t') fixed += "  "; else fixed += c; }
            d.lines.push_back(fixed);
            line.clear();
        } else {
            line += raw[i];
        }
    }
    if (d.lines.empty()) d.lines.push_back("");
    d.cur = d.anchor = {};
    d.dirty = false;
    d.undo.clear();
    d.redo.clear();
    d.mtime = fs::last_write_time(p, ec);
    validate(d);
    return true;
}

bool XmlEditor::open_file(const std::string& name) {
    if (std::find(files_.begin(), files_.end(), name) == files_.end()) return false;
    for (size_t i = 0; i < docs_.size(); ++i) {
        if (docs_[i].name == name) { cur_ = static_cast<int>(i); return true; }
    }
    Doc d;
    d.name = name;
    if (!load_doc(d)) return false;
    docs_.push_back(std::move(d));
    cur_ = static_cast<int>(docs_.size()) - 1;
    return true;
}

void XmlEditor::validate(Doc& d) {
    const std::string text = join(d.lines, false);
    tinyxml2::XMLDocument x;
    const tinyxml2::XMLError err = x.Parse(text.c_str(), text.size());
    d.valid = err == tinyxml2::XML_SUCCESS;
    d.err_line = -1;
    d.err_msg.clear();
    if (!d.valid) {
        d.err_line = x.ErrorLineNum() - 1;
        d.err_msg = x.ErrorStr() ? x.ErrorStr() : "XML invalido";
        return;
    }
    const tinyxml2::XMLElement* root = x.RootElement();
    const std::string rn = root ? root->Name() : "";
    if (rn != "interface" && rn != "theme") {
        d.valid = false;
        d.err_msg = "Raiz deve ser <interface> (ou <theme>), encontrado <" + rn + ">";
        d.err_line = 0;
    }
}

bool XmlEditor::save_doc(Doc& d) {
    validate(d);
    if (!d.valid) {
        status_ = "Nao salvo - XML invalido (linha " + std::to_string(d.err_line + 1) + "): " + d.err_msg;
        status_error_ = true;
        status_time_ = 6.f;
        return false;
    }
    const fs::path p = path_of(d.name);
    std::error_code ec;
    if (!d.backed_up && fs::exists(p, ec)) {
        const fs::path dir = fs::path(burpos::data_dir()) / "editor_backups";
        fs::create_directories(dir, ec);
        std::time_t now = std::time(nullptr);
        char stamp[32]{};
        if (const std::tm* tm = std::localtime(&now)) std::strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", tm);
        fs::copy_file(p, dir / (d.name + "." + stamp + ".bak"), fs::copy_options::overwrite_existing, ec);
        d.backed_up = true;
    }
    const fs::path tmp = p.string() + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) {
            status_ = "Falha ao gravar " + d.name;
            status_error_ = true;
            status_time_ = 6.f;
            return false;
        }
        const std::string data = join(d.lines, d.crlf) + (d.crlf ? "\r\n" : "\n");
        out.write(data.data(), static_cast<std::streamsize>(data.size()));
        out.flush();
        if (!out) {
            status_ = "Falha ao gravar " + d.name;
            status_error_ = true;
            status_time_ = 6.f;
            return false;
        }
    }
    fs::rename(tmp, p, ec);
    if (ec) {
        fs::remove(p, ec);
        std::error_code ec2;
        fs::rename(tmp, p, ec2);
        if (ec2) {
            status_ = "Falha ao substituir " + d.name + ": " + ec2.message();
            status_error_ = true;
            status_time_ = 6.f;
            return false;
        }
    }
    d.dirty = false;
    d.mtime = fs::last_write_time(p, ec);
    status_ = "Salvo: " + d.name + " (a tela recarrega sozinha)";
    status_error_ = false;
    status_time_ = 3.5f;
    message_ = "Editor XML: " + d.name + " salvo";
    return true;
}

// -------------------------------------------------------------- edicao ----

void XmlEditor::push_undo(Doc& d, int kind) {
    const long long t = now_ms();
    if (kind != 0 && kind == d.last_kind && t - d.last_edit_ms < 900 && !d.undo.empty()) {
        d.last_edit_ms = t;
        d.redo.clear();
        return;  // digitacao continua agrupada no mesmo passo
    }
    d.undo.push_back({d.lines, d.cur, d.anchor});
    if (d.undo.size() > kMaxUndo) d.undo.erase(d.undo.begin());
    d.redo.clear();
    d.last_kind = kind;
    d.last_edit_ms = t;
}

void XmlEditor::undo(Doc& d) {
    if (d.undo.empty()) return;
    d.redo.push_back({d.lines, d.cur, d.anchor});
    Snapshot s = std::move(d.undo.back());
    d.undo.pop_back();
    d.lines = std::move(s.lines);
    d.cur = s.cur;
    d.anchor = s.anchor;
    d.last_kind = 0;
    edited(d);
}

void XmlEditor::redo(Doc& d) {
    if (d.redo.empty()) return;
    d.undo.push_back({d.lines, d.cur, d.anchor});
    Snapshot s = std::move(d.redo.back());
    d.redo.pop_back();
    d.lines = std::move(s.lines);
    d.cur = s.cur;
    d.anchor = s.anchor;
    d.last_kind = 0;
    edited(d);
}

void XmlEditor::sel_range(const Doc& d, Pos& a, Pos& b) const {
    a = d.anchor;
    b = d.cur;
    if (b.line < a.line || (b.line == a.line && b.col < a.col)) std::swap(a, b);
}

std::string XmlEditor::selection_text(const Doc& d) const {
    if (!has_sel(d)) return {};
    Pos a, b;
    sel_range(d, a, b);
    if (a.line == b.line) return d.lines[static_cast<size_t>(a.line)].substr(static_cast<size_t>(a.col), static_cast<size_t>(b.col - a.col));
    std::string out = d.lines[static_cast<size_t>(a.line)].substr(static_cast<size_t>(a.col)) + "\n";
    for (int i = a.line + 1; i < b.line; ++i) out += d.lines[static_cast<size_t>(i)] + "\n";
    out += d.lines[static_cast<size_t>(b.line)].substr(0, static_cast<size_t>(b.col));
    return out;
}

void XmlEditor::delete_selection(Doc& d) {
    if (!has_sel(d)) return;
    Pos a, b;
    sel_range(d, a, b);
    std::string& first = d.lines[static_cast<size_t>(a.line)];
    const std::string tail = d.lines[static_cast<size_t>(b.line)].substr(static_cast<size_t>(b.col));
    first = first.substr(0, static_cast<size_t>(a.col)) + tail;
    d.lines.erase(d.lines.begin() + a.line + 1, d.lines.begin() + b.line + 1);
    d.cur = d.anchor = a;
}

void XmlEditor::insert_text(Doc& d, const std::string& raw) {
    std::string text;
    for (size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] == '\r') { if (i + 1 < raw.size() && raw[i + 1] == '\n') continue; text += '\n'; }
        else if (raw[i] == '\t') text += "  ";
        else text += raw[i];
    }
    delete_selection(d);
    std::string& line = d.lines[static_cast<size_t>(d.cur.line)];
    const std::string tail = line.substr(static_cast<size_t>(d.cur.col));
    line.erase(static_cast<size_t>(d.cur.col));
    size_t start = 0;
    int row = d.cur.line;
    while (true) {
        const size_t nl = text.find('\n', start);
        if (nl == std::string::npos) {
            d.lines[static_cast<size_t>(row)] += text.substr(start);
            d.cur.line = row;
            d.cur.col = static_cast<int>(d.lines[static_cast<size_t>(row)].size());
            d.lines[static_cast<size_t>(row)] += tail;
            break;
        }
        d.lines[static_cast<size_t>(row)] += text.substr(start, nl - start);
        d.lines.insert(d.lines.begin() + row + 1, "");
        ++row;
        start = nl + 1;
    }
    d.anchor = d.cur;
}

void XmlEditor::edited(Doc& d) {
    d.dirty = true;
    validate_timer_ = 0.35f;
    d.cur.line = std::clamp(d.cur.line, 0, static_cast<int>(d.lines.size()) - 1);
    d.cur.col = std::clamp(d.cur.col, 0, static_cast<int>(d.lines[static_cast<size_t>(d.cur.line)].size()));
    ensure_visible(d);
}

int XmlEditor::visible_lines() const {
    return std::max(1, static_cast<int>((code_rect().h - 8.f) / kLineH));
}

void XmlEditor::ensure_visible(Doc& d) {
    const int vis = visible_lines();
    if (d.cur.line < d.scroll_y) d.scroll_y = d.cur.line;
    if (d.cur.line >= d.scroll_y + vis) d.scroll_y = d.cur.line - vis + 1;
    d.scroll_y = std::clamp(d.scroll_y, 0, std::max(0, static_cast<int>(d.lines.size()) - 1));
    const float adv = r_.mono_advance(kFont);
    const int vis_cols = std::max(8, static_cast<int>((code_rect().w - kGutter - 24.f) / adv));
    const int col = cols_to(d.lines[static_cast<size_t>(d.cur.line)], d.cur.col);
    if (col < d.scroll_x) d.scroll_x = col;
    if (col >= d.scroll_x + vis_cols) d.scroll_x = col - vis_cols + 1;
    d.scroll_x = std::max(0, d.scroll_x);
}

void XmlEditor::move_cursor(Doc& d, Pos p, bool extend) {
    p.line = std::clamp(p.line, 0, static_cast<int>(d.lines.size()) - 1);
    p.col = std::clamp(p.col, 0, static_cast<int>(d.lines[static_cast<size_t>(p.line)].size()));
    d.cur = p;
    if (!extend) d.anchor = p;
    ensure_visible(d);
}

void XmlEditor::select_word(Doc& d) {
    const std::string& s = d.lines[static_cast<size_t>(d.cur.line)];
    int b = d.cur.col, e = d.cur.col;
    while (b > 0 && is_word(s[static_cast<size_t>(b) - 1])) --b;
    while (e < static_cast<int>(s.size()) && is_word(s[static_cast<size_t>(e)])) ++e;
    d.anchor = {d.cur.line, b};
    d.cur = {d.cur.line, e};
}

XmlEditor::Pos XmlEditor::hit_test(float mx, float my, const Doc& d) const {
    const Rect c = code_rect();
    int line = d.scroll_y + static_cast<int>(std::floor((my - c.y - 4.f) / kLineH));
    line = std::clamp(line, 0, static_cast<int>(d.lines.size()) - 1);
    const float adv = const_cast<Renderer&>(r_).mono_advance(kFont);
    int col = d.scroll_x + static_cast<int>(std::lround((mx - c.x - kGutter) / adv));
    col = std::max(0, col);
    return {line, pos_from_col(d.lines[static_cast<size_t>(line)], col)};
}

void XmlEditor::clamp_window() {
    w_ = std::clamp(w_, 700.f, r_.width());
    h_ = std::clamp(h_, 420.f, r_.height());
    x_ = std::clamp(x_, -w_ + 120.f, r_.width() - 120.f);
    y_ = std::clamp(y_, 0.f, r_.height() - kTitleH);
}

// --------------------------------------------------------------- teclado ----

void XmlEditor::handle_key(const SDL_KeyboardEvent& k) {
    Doc* dp = doc();
    const bool ctrl = (k.keysym.mod & KMOD_CTRL) != 0;
    const bool shift = (k.keysym.mod & KMOD_SHIFT) != 0;
    const SDL_Keycode key = k.keysym.sym;
    if (!dp) return;
    Doc& d = *dp;

    if (ctrl) {
        switch (key) {
            case SDLK_s: save_doc(d); return;
            case SDLK_z: if (shift) redo(d); else undo(d); return;
            case SDLK_y: redo(d); return;
            case SDLK_a:
                d.anchor = {0, 0};
                d.cur = {static_cast<int>(d.lines.size()) - 1, static_cast<int>(d.lines.back().size())};
                return;
            case SDLK_c:
                if (has_sel(d)) SDL_SetClipboardText(selection_text(d).c_str());
                return;
            case SDLK_x:
                if (has_sel(d)) {
                    SDL_SetClipboardText(selection_text(d).c_str());
                    push_undo(d, 0);
                    delete_selection(d);
                    edited(d);
                }
                return;
            case SDLK_v:
                if (SDL_HasClipboardText()) {
                    char* clip = SDL_GetClipboardText();
                    if (clip) {
                        push_undo(d, 0);
                        insert_text(d, clip);
                        SDL_free(clip);
                        edited(d);
                    }
                }
                return;
            case SDLK_d: {  // duplica a linha
                push_undo(d, 0);
                d.lines.insert(d.lines.begin() + d.cur.line + 1, d.lines[static_cast<size_t>(d.cur.line)]);
                ++d.cur.line;
                d.anchor = d.cur;
                edited(d);
                return;
            }
            case SDLK_HOME: move_cursor(d, {0, 0}, shift); return;
            case SDLK_END: move_cursor(d, {static_cast<int>(d.lines.size()) - 1, static_cast<int>(d.lines.back().size())}, shift); return;
            case SDLK_LEFT: {
                const std::string& s = d.lines[static_cast<size_t>(d.cur.line)];
                int p = d.cur.col;
                if (p == 0 && d.cur.line > 0) { move_cursor(d, {d.cur.line - 1, static_cast<int>(d.lines[static_cast<size_t>(d.cur.line) - 1].size())}, shift); return; }
                while (p > 0 && !is_word(s[static_cast<size_t>(p) - 1])) p = prev_pos(s, p);
                while (p > 0 && is_word(s[static_cast<size_t>(p) - 1])) p = prev_pos(s, p);
                move_cursor(d, {d.cur.line, p}, shift);
                return;
            }
            case SDLK_RIGHT: {
                const std::string& s = d.lines[static_cast<size_t>(d.cur.line)];
                int p = d.cur.col;
                const int n = static_cast<int>(s.size());
                if (p >= n && d.cur.line + 1 < static_cast<int>(d.lines.size())) { move_cursor(d, {d.cur.line + 1, 0}, shift); return; }
                while (p < n && !is_word(s[static_cast<size_t>(p)])) p = next_pos(s, p);
                while (p < n && is_word(s[static_cast<size_t>(p)])) p = next_pos(s, p);
                move_cursor(d, {d.cur.line, p}, shift);
                return;
            }
            default: break;
        }
        return;
    }

    const std::string& line = d.lines[static_cast<size_t>(d.cur.line)];
    switch (key) {
        case SDLK_LEFT:
            if (has_sel(d) && !shift) { Pos a, b; sel_range(d, a, b); move_cursor(d, a, false); }
            else if (d.cur.col > 0) move_cursor(d, {d.cur.line, prev_pos(line, d.cur.col)}, shift);
            else if (d.cur.line > 0) move_cursor(d, {d.cur.line - 1, static_cast<int>(d.lines[static_cast<size_t>(d.cur.line) - 1].size())}, shift);
            break;
        case SDLK_RIGHT:
            if (has_sel(d) && !shift) { Pos a, b; sel_range(d, a, b); move_cursor(d, b, false); }
            else if (d.cur.col < static_cast<int>(line.size())) move_cursor(d, {d.cur.line, next_pos(line, d.cur.col)}, shift);
            else if (d.cur.line + 1 < static_cast<int>(d.lines.size())) move_cursor(d, {d.cur.line + 1, 0}, shift);
            break;
        case SDLK_UP:
        case SDLK_DOWN: {
            const int dir = key == SDLK_UP ? -1 : 1;
            const int ny = d.cur.line + dir;
            if (ny < 0) { move_cursor(d, {0, 0}, shift); break; }
            if (ny >= static_cast<int>(d.lines.size())) { move_cursor(d, {d.cur.line, static_cast<int>(line.size())}, shift); break; }
            move_cursor(d, {ny, pos_from_col(d.lines[static_cast<size_t>(ny)], cols_to(line, d.cur.col))}, shift);
            break;
        }
        case SDLK_PAGEUP: move_cursor(d, {d.cur.line - visible_lines(), d.cur.col}, shift); break;
        case SDLK_PAGEDOWN: move_cursor(d, {d.cur.line + visible_lines(), d.cur.col}, shift); break;
        case SDLK_HOME: {
            int first = 0;
            while (first < static_cast<int>(line.size()) && line[static_cast<size_t>(first)] == ' ') ++first;
            move_cursor(d, {d.cur.line, d.cur.col == first ? 0 : first}, shift);
            break;
        }
        case SDLK_END: move_cursor(d, {d.cur.line, static_cast<int>(line.size())}, shift); break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER: {
            push_undo(d, 0);
            int indent = 0;
            while (indent < static_cast<int>(line.size()) && line[static_cast<size_t>(indent)] == ' ') ++indent;
            insert_text(d, "\n" + std::string(static_cast<size_t>(indent), ' '));
            edited(d);
            break;
        }
        case SDLK_BACKSPACE:
            push_undo(d, 2);
            if (has_sel(d)) delete_selection(d);
            else if (d.cur.col > 0) {
                std::string& l = d.lines[static_cast<size_t>(d.cur.line)];
                const int p = prev_pos(l, d.cur.col);
                l.erase(static_cast<size_t>(p), static_cast<size_t>(d.cur.col - p));
                d.cur.col = p;
                d.anchor = d.cur;
            } else if (d.cur.line > 0) {
                const int prev = d.cur.line - 1;
                const int col = static_cast<int>(d.lines[static_cast<size_t>(prev)].size());
                d.lines[static_cast<size_t>(prev)] += d.lines[static_cast<size_t>(d.cur.line)];
                d.lines.erase(d.lines.begin() + d.cur.line);
                d.cur = d.anchor = {prev, col};
            }
            edited(d);
            break;
        case SDLK_DELETE:
            push_undo(d, 3);
            if (has_sel(d)) delete_selection(d);
            else if (d.cur.col < static_cast<int>(line.size())) {
                std::string& l = d.lines[static_cast<size_t>(d.cur.line)];
                const int n = next_pos(l, d.cur.col);
                l.erase(static_cast<size_t>(d.cur.col), static_cast<size_t>(n - d.cur.col));
            } else if (d.cur.line + 1 < static_cast<int>(d.lines.size())) {
                d.lines[static_cast<size_t>(d.cur.line)] += d.lines[static_cast<size_t>(d.cur.line) + 1];
                d.lines.erase(d.lines.begin() + d.cur.line + 1);
            }
            edited(d);
            break;
        case SDLK_TAB: {
            push_undo(d, 0);
            Pos a, b;
            sel_range(d, a, b);
            if (has_sel(d) && a.line != b.line) {  // (des)indenta bloco
                for (int i = a.line; i <= b.line; ++i) {
                    std::string& l = d.lines[static_cast<size_t>(i)];
                    if (shift) { size_t n = 0; while (n < 2 && n < l.size() && l[n] == ' ') ++n; l.erase(0, n); }
                    else l.insert(0, "  ");
                }
                d.cur.col = 0; d.anchor.col = 0;
            } else if (shift) {
                std::string& l = d.lines[static_cast<size_t>(d.cur.line)];
                size_t n = 0;
                while (n < 2 && n < l.size() && l[n] == ' ') ++n;
                l.erase(0, n);
                d.cur.col = std::max(0, d.cur.col - static_cast<int>(n));
                d.anchor = d.cur;
            } else {
                insert_text(d, "  ");
            }
            edited(d);
            break;
        }
        case SDLK_ESCAPE:
            d.anchor = d.cur;
            break;
        default: break;
    }
}

// ---------------------------------------------------------------- eventos ----

bool XmlEditor::on_event(const SDL_Event& e) {
    if (!enabled_) return false;

    if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_F12 && e.key.repeat == 0) {
        toggle();
        return true;
    }
    if (!open_) return false;

    float mx = 0.f, my = 0.f;
    auto mouse_pos = [&](int px, int py) { r_.screen_to_virtual(px, py, mx, my); };

    switch (e.type) {
        case SDL_KEYDOWN:
            handle_key(e.key);
            return true;
        case SDL_KEYUP:
            return true;
        case SDL_TEXTINPUT: {
            if (Doc* d = doc()) {
                const std::string t = e.text.text;
                if (!t.empty() && static_cast<unsigned char>(t[0]) >= 32) {
                    push_undo(*d, 1);
                    insert_text(*d, t);
                    edited(*d);
                }
            }
            return true;
        }
        case SDL_TEXTEDITING:
            return true;
        case SDL_MOUSEWHEEL: {
            int px = 0, py = 0;
            SDL_GetMouseState(&px, &py);
            mouse_pos(px, py);
            if (!inside({x_, y_, w_, h_}, mx, my)) return false;
            if (Doc* d = doc(); d && inside(code_rect(), mx, my) && !minimized_) {
                if (SDL_GetModState() & KMOD_SHIFT) d->scroll_x = std::max(0, d->scroll_x - e.wheel.y * 4);
                else d->scroll_y = std::clamp(d->scroll_y - e.wheel.y * 3, 0, std::max(0, static_cast<int>(d->lines.size()) - 1));
            } else if (inside(side_rect(), mx, my)) {
                side_scroll_ = std::clamp(side_scroll_ - e.wheel.y, 0, std::max(0, static_cast<int>(files_.size()) - 1));
            }
            return true;
        }
        case SDL_MOUSEBUTTONDOWN: {
            if (e.button.button != SDL_BUTTON_LEFT) return false;
            mouse_pos(e.button.x, e.button.y);
            if (!inside({x_, y_, w_, h_}, mx, my)) return false;
            if (inside(close_rect(), mx, my)) { toggle(); return true; }
            if (inside(min_rect(), mx, my)) { minimized_ = !minimized_; return true; }
            if (inside(title_rect(), mx, my)) {
                dragging_ = true;
                drag_dx_ = mx - x_;
                drag_dy_ = my - y_;
                if (e.button.clicks == 2) minimized_ = !minimized_;
                return true;
            }
            if (minimized_) return true;
            if (inside(grip_rect(), mx, my)) { resizing_ = true; return true; }
            Doc* d = doc();
            for (int i = 0; i < 4; ++i) {
                if (!inside(button_rect(i), mx, my) || !d) continue;
                if (i == 0) save_doc(*d);
                else if (i == 1) undo(*d);
                else if (i == 2) redo(*d);
                else if (i == 3) {  // reverter do disco
                    if (load_doc(*d)) { status_ = "Revertido do disco: " + d->name; status_error_ = false; status_time_ = 3.f; }
                }
                return true;
            }
            if (inside(side_rect(), mx, my)) {
                const int row = side_scroll_ + static_cast<int>((my - side_rect().y - 6.f) / 30.f);
                if (row >= 0 && row < static_cast<int>(files_.size())) open_file(files_[static_cast<size_t>(row)]);
                return true;
            }
            if (d && inside(code_rect(), mx, my)) {
                const Pos p = hit_test(mx, my, *d);
                if (e.button.clicks >= 3) {
                    d->anchor = {p.line, 0};
                    d->cur = {p.line, static_cast<int>(d->lines[static_cast<size_t>(p.line)].size())};
                } else if (e.button.clicks == 2) {
                    d->cur = p;
                    select_word(*d);
                } else {
                    move_cursor(*d, p, (SDL_GetModState() & KMOD_SHIFT) != 0);
                    selecting_ = true;
                }
            }
            return true;
        }
        case SDL_MOUSEBUTTONUP:
            if (e.button.button == SDL_BUTTON_LEFT && (dragging_ || resizing_ || selecting_)) {
                dragging_ = resizing_ = selecting_ = false;
                return true;
            }
            return false;
        case SDL_MOUSEMOTION: {
            mouse_pos(e.motion.x, e.motion.y);
            hover_btn_ = -1;
            for (int i = 0; i < 4; ++i)
                if (inside(button_rect(i), mx, my)) hover_btn_ = i;
            if (dragging_) { x_ = mx - drag_dx_; y_ = my - drag_dy_; clamp_window(); return true; }
            if (resizing_) { w_ = mx - x_ + 10.f; h_ = my - y_ + 10.f; clamp_window(); if (Doc* d = doc()) ensure_visible(*d); return true; }
            if (selecting_) {
                if (Doc* d = doc()) {
                    Pos p = hit_test(mx, my, *d);
                    move_cursor(*d, p, true);
                }
                return true;
            }
            return false;
        }
        default: break;
    }
    return false;
}

void XmlEditor::update(float dt) {
    if (!enabled_ || !open_) return;
    t_ += dt;
    status_time_ = std::max(0.f, status_time_ - dt);

    if (validate_timer_ >= 0.f) {
        validate_timer_ -= dt;
        if (validate_timer_ < 0.f) {
            if (Doc* d = doc()) validate(*d);
            validate_timer_ = -1.f;
        }
    }
    files_timer_ += dt;
    if (files_timer_ > 2.f) { files_timer_ = 0.f; refresh_file_list(); }

    disk_timer_ += dt;
    if (disk_timer_ > 1.f) {
        disk_timer_ = 0.f;
        if (Doc* d = doc()) {
            std::error_code ec;
            const auto m = fs::last_write_time(path_of(d->name), ec);
            if (!ec && m != d->mtime) {
                if (!d->dirty) { load_doc(*d); status_ = d->name + " recarregado (alterado no disco)"; status_error_ = false; status_time_ = 3.f; }
                else { d->mtime = m; status_ = d->name + " mudou no disco; salvar sobrescreve"; status_error_ = true; status_time_ = 5.f; }
            }
        }
    }
}

// ------------------------------------------------------------------ desenho ----

void XmlEditor::draw() {
    if (!enabled_) return;

    if (!open_) {  // selo discreto indicando modo desenvolvedor ativo
        const float w = 112.f, h = 30.f, x = 20.f, y = r_.height() - 46.f;
        r_.rrect(x, y, w, h, 15.f, Color{20, 26, 40, 190});
        r_.rrect_outline(x, y, w, h, 15.f, 1.2f, Color{70, 150, 255, 140});
        r_.text("DEV  F12", 15.f, Color{150, 195, 255, 235}, x + w * 0.5f, y + h * 0.5f, Anchor::MC, true);
        return;
    }

    const float wh = minimized_ ? kTitleH : h_;
    r_.shadow(x_, y_, w_, wh, 14.f, 34.f, Color{0, 0, 0, 255}, 10.f);
    r_.rrect(x_, y_, w_, wh, 14.f, kBody);
    r_.rrect(x_, y_, w_, kTitleH, 14.f, kTitle);
    if (!minimized_) r_.rect(x_, y_ + 20.f, w_, kTitleH - 20.f, kTitle);
    r_.rrect_outline(x_, y_, w_, wh, 14.f, 1.3f, Color{90, 160, 255, 90});

    // barra de titulo
    r_.circle(x_ + 22.f, y_ + kTitleH * 0.5f, 5.f, kAccent);
    Doc* d = doc();
    std::string title = "Editor XML  -  Desenvolvedor";
    if (d) title = "Editor XML  -  " + d->name + (d->dirty ? "  *" : "");
    r_.text(title, 17.f, kText, x_ + 40.f, y_ + kTitleH * 0.5f, Anchor::ML, true);
    const Rect cr = close_rect(), mr = min_rect();
    r_.rrect(cr.x, cr.y, cr.w, cr.h, 8.f, Color{255, 100, 112, 70});
    r_.text("x", 18.f, kText, cr.x + cr.w * 0.5f, cr.y + cr.h * 0.5f - 1.f, Anchor::MC, true);
    r_.rrect(mr.x, mr.y, mr.w, mr.h, 8.f, Color{255, 255, 255, 28});
    r_.rect(mr.x + 8.f, mr.y + mr.h * 0.5f, 12.f, 2.f, kText);
    if (minimized_) return;

    // barra de ferramentas
    r_.rect(x_, y_ + kTitleH, w_, kToolH, Color{22, 28, 40, 255});
    const char* names[] = {"Salvar", "Desfazer", "Refazer", "Reverter"};
    for (int i = 0; i < 4; ++i) {
        const Rect b = button_rect(i);
        const bool hot = hover_btn_ == i;
        r_.rrect(b.x, b.y, b.w, b.h, 13.f, i == 0 ? Color{70, 150, 255, static_cast<uint8_t>(hot ? 230 : 170)} : Color{255, 255, 255, static_cast<uint8_t>(hot ? 48 : 24)});
        r_.text(names[i], 15.f, kText, b.x + b.w * 0.5f, b.y + b.h * 0.5f, Anchor::MC, i == 0);
    }
    r_.text("Ctrl+S salvar   Ctrl+Z desfazer   F12 fechar", 14.f, kDim, x_ + w_ - 16.f, y_ + kTitleH + kToolH * 0.5f, Anchor::MR);

    // lista de arquivos
    const Rect sr = side_rect();
    r_.rect(sr.x, sr.y, sr.w, sr.h, kSide);
    r_.rect(sr.x + sr.w - 1.f, sr.y, 1.f, sr.h, kLine);
    r_.clip(sr.x, sr.y, sr.w, sr.h);
    r_.text("layouts/", 14.f, kDim, sr.x + 14.f, sr.y + 16.f, Anchor::ML, true);
    for (int i = side_scroll_; i < static_cast<int>(files_.size()); ++i) {
        const float ry = sr.y + 30.f + static_cast<float>(i - side_scroll_) * 30.f;
        if (ry > sr.y + sr.h) break;
        const std::string& name = files_[static_cast<size_t>(i)];
        const bool active = d && d->name == name;
        if (active) r_.rrect(sr.x + 6.f, ry, sr.w - 12.f, 26.f, 8.f, Color{70, 150, 255, 70});
        bool dirty = false, bad = false;
        for (const auto& dd : docs_) if (dd.name == name) { dirty = dd.dirty; bad = !dd.valid; }
        r_.text(name, 15.f, active ? kText : Color{170, 180, 200, 255}, sr.x + 16.f, ry + 13.f, Anchor::ML, active);
        if (bad) r_.circle(sr.x + sr.w - 20.f, ry + 13.f, 4.f, kBad);
        else if (dirty) r_.circle(sr.x + sr.w - 20.f, ry + 13.f, 4.f, Color{255, 200, 90, 255});
    }
    r_.unclip();

    // area de codigo
    const Rect cr2 = code_rect();
    r_.rect(cr2.x, cr2.y + 0.f, cr2.w, cr2.h, kPanel);
    if (d) {
        r_.clip(cr2.x, cr2.y, cr2.w, cr2.h);
        r_.rect(cr2.x, cr2.y, kGutter - 6.f, cr2.h, Color{255, 255, 255, 8});
        const float adv = r_.mono_advance(kFont);
        const std::vector<int> states = compute_states(d->lines);
        const int vis = visible_lines() + 1;
        Pos sa, sb;
        sel_range(*d, sa, sb);
        const bool sel = has_sel(*d);
        std::vector<Tok> toks;
        for (int li = d->scroll_y; li < std::min(static_cast<int>(d->lines.size()), d->scroll_y + vis); ++li) {
            const std::string& s = d->lines[static_cast<size_t>(li)];
            const float ly = cr2.y + 4.f + static_cast<float>(li - d->scroll_y) * kLineH;
            const float tx = cr2.x + kGutter - static_cast<float>(d->scroll_x) * adv;
            if (li == d->cur.line && !sel) r_.rect(cr2.x + kGutter - 6.f, ly, cr2.w, kLineH, Color{255, 255, 255, 10});
            if (li == d->err_line) r_.rect(cr2.x + kGutter - 6.f, ly, cr2.w, kLineH, Color{255, 90, 100, 36});
            if (sel && li >= sa.line && li <= sb.line) {
                const int c0 = li == sa.line ? cols_to(s, sa.col) : 0;
                const int c1 = li == sb.line ? cols_to(s, sb.col) : cols_to(s, static_cast<int>(s.size())) + 1;
                r_.rect(tx + static_cast<float>(c0) * adv, ly, std::max(2.f, static_cast<float>(c1 - c0) * adv), kLineH, kSel);
            }
            r_.text(std::to_string(li + 1), 14.f, li == d->err_line ? kBad : (li == d->cur.line ? kText : kDim),
                    cr2.x + kGutter - 16.f, ly + kLineH * 0.5f, Anchor::MR);
            // tokens da linha
            toks.clear();
            int st = states[static_cast<size_t>(li)];
            tokenize(s, st, toks);
            r_.clip(cr2.x + kGutter - 6.f, cr2.y, cr2.w - kGutter + 6.f, cr2.h);
            for (const Tok& t : toks) {
                const int c0 = cols_to(s, t.b);
                const float px = tx + static_cast<float>(c0) * adv;
                if (px > cr2.x + cr2.w) break;
                r_.text_mono(s.substr(static_cast<size_t>(t.b), static_cast<size_t>(t.e - t.b)), kFont, t.c, px, ly + 1.f);
            }
            if (li == d->cur.line && std::fmod(t_, 1.0f) < 0.6f) {
                const float cx = tx + static_cast<float>(cols_to(s, d->cur.col)) * adv;
                r_.rect(cx, ly + 2.f, 2.f, kLineH - 4.f, Color{255, 255, 255, 240});
            }
            r_.clip(cr2.x, cr2.y, cr2.w, cr2.h);
        }
        r_.unclip();
    } else {
        r_.text("Nenhum arquivo em layouts/", 20.f, kDim, cr2.x + cr2.w * 0.5f, cr2.y + cr2.h * 0.5f, Anchor::MC);
    }

    // barra de status
    const float sy = y_ + h_ - kStatusH;
    r_.rect(x_, sy, w_, kStatusH, Color{12, 16, 24, 255});
    std::string left;
    Color lc = kOk;
    if (status_time_ > 0.f && !status_.empty()) { left = status_; lc = status_error_ ? kBad : kOk; }
    else if (d && !d->valid) { left = "Linha " + std::to_string(d->err_line + 1) + ": " + d->err_msg; lc = kBad; }
    else if (d) left = "XML valido";
    r_.text(left, 14.f, lc, x_ + 14.f, sy + kStatusH * 0.5f, Anchor::ML, false,
            std::min(1.f, (w_ - 330.f) / std::max(1.f, r_.text_width(left, 14.f))));
    if (d) {
        const std::string pos = "Ln " + std::to_string(d->cur.line + 1) + ", Col " + std::to_string(cols_to(d->lines[static_cast<size_t>(d->cur.line)], d->cur.col) + 1) +
                                "   " + (d->crlf ? "CRLF" : "LF") + "   UTF-8";
        r_.text(pos, 14.f, kDim, x_ + w_ - 36.f, sy + kStatusH * 0.5f, Anchor::MR);
    }
    // alca de redimensionar
    const Rect g = grip_rect();
    for (int i = 0; i < 3; ++i)
        r_.ribbon({{g.x + 6.f + static_cast<float>(i) * 5.f, g.y + g.h - 4.f}, {g.x + g.w - 4.f, g.y + 8.f + static_cast<float>(i) * 5.f}}, 1.6f, Color{200, 215, 240, 90});
}

}  // namespace burpos::dev
