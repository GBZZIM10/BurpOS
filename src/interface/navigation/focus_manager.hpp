#pragma once
// focus_manager.hpp - foco e navegacao entre os grupos navegaveis de um layout XML.
// Memoria de navegacao: o indice de cada grupo e o grupo focado sobrevivem a
// recargas de layout e a mudancas de dataset (ficam em FocusView).

#include <string>
#include <vector>

#include "core/state.hpp"
#include "interface/layout/data_model.hpp"
#include "interface/layout/layout_engine.hpp"
#include "interface/layout/layout_node.hpp"

namespace burpos {

class FocusManager {
public:
    // Recoleta os grupos do layout; mantem foco/indices e recupera foco invalido.
    void rebuild(const layout::Node& root, const layout::DataModel& model);

    // Move foco/selecao. Devolve o comando XML disparado (vazio = nada) ou "back".
    std::string handle(InputAction action, const layout::DataModel& model);

    void update(float dt);

    void focus(const std::string& key);
    void select(const std::string& key, int index);
    int index(const std::string& key) const;

    layout::FocusView& view() { return view_; }
    const layout::FocusView& view() const { return view_; }

private:
    using Group = layout::LayoutEngine::Group;

    const Group* current() const;
    const Group* find(const std::string& key) const;
    bool move_focus(InputAction dir);  // salto espacial entre grupos
    bool step(const Group& g, InputAction dir, const layout::DataModel& model, std::string& cmd);
    void clamp_all();

    std::vector<Group> groups_;
    layout::FocusView view_;
    std::string tabs_key_;  // grupo marcado com tabs="true" (L1/R1)
};

}  // namespace burpos
