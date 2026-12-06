#pragma once

#include <string>
#include <vector>

#include "interface/layout/data_model.hpp"
#include "interface/layout/layout_node.hpp"
#include "interface/renderer.hpp"

namespace burpos::layout {

// Desenha uma arvore de Node usando apenas a API publica do Renderer (SDL2).
//
// Ancoras: top-left (padrao), top-center, top-right, center-left, center,
// center-right, bottom-left, bottom-center, bottom-right. x/y sao deslocamentos
// a partir do ponto de ancora; valores negativos andam para a esquerda/cima.
class LayoutEngine {
public:
    // Elemento navegavel: aba (navigation), colecao ligada a dataset, ou botao com action.
    struct Group {
        const Node* node = nullptr;
        std::string key;
        int count = 0;
        bool vertical = false;
        bool grid = false;
        int columns = 1;
    };

    // Sem dados nem foco (uso estatico).
    void render(Renderer& renderer, const Node& root);
    void render(Renderer& renderer, const Node& root, const DataModel& model, FocusView& view);

    static void collect_groups(const Node& root, const DataModel& model, std::vector<Group>& out);
    static std::string group_key(const Node& node);

    // kind: 0 = action, 1 = options, 2 = on_select
    static std::string item_command(const Group& g, int index, const DataModel& model, int kind);

    static std::string expand(const std::string& text, const DataModel& model, const Fields* row,
                              const FocusView* view);
    static bool truthy(const std::string& expr, const DataModel& model, const Fields* row,
                       const FocusView* view);

private:
    struct Rect {
        float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
    };
    struct Ctx {
        const DataModel* model = nullptr;
        FocusView* view = nullptr;
        const Fields* row = nullptr;
        float k = 1.f;       // escala (itens em foco crescem)
        float alpha = 1.f;   // opacidade herdada
        int state = 0;       // 0 normal, 1 selecionado sem foco, 2 selecionado com foco
    };

    static float resolve(const Dimension& d, float parent, float k);
    Rect box_of(Renderer& r, const Node& n, const Rect& parent, const Ctx& c) const;
    void draw_node(Renderer& r, const Node& n, const Rect& bounds, const Ctx& c);
    void draw_children(Renderer& r, const Node& n, const Rect& bounds, const Ctx& c);
    void draw_collection(Renderer& r, const Node& n, const Rect& bounds, const Ctx& c);
    void draw_button(Renderer& r, const Node& n, const Rect& b, const Ctx& c);
    static bool eligible(const Node& n, const Ctx& c);
};

}  // namespace burpos::layout
