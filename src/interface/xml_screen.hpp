#pragma once
// xml_screen.hpp - tela completa descrita por um arquivo XML em layouts/.
// O C++ so fornece dados (DataModel) e trata os comandos devolvidos por handle().

#include <string>

#include "core/state.hpp"
#include "interface/layout/data_model.hpp"
#include "interface/layout/layout_engine.hpp"
#include "interface/layout/layout_loader.hpp"
#include "interface/navigation/focus_manager.hpp"
#include "interface/renderer.hpp"

namespace burpos {

class XmlScreen {
public:
    bool load(const std::string& path);
    const std::string& error() const { return loader_.error(); }
    bool ok() const { return ok_; }

    layout::DataModel& model() { return model_; }
    // Chame depois de alterar datasets para atualizar foco e limites.
    void refresh();

    // Devolve o comando XML disparado ("back" para voltar, "" se nada).
    std::string handle(InputAction action);
    void update(float dt);
    void draw(Renderer& renderer);

    void focus(const std::string& key) { focus_.focus(key); }
    void select(const std::string& key, int index) { focus_.select(key, index); }
    int selected(const std::string& key) const { return focus_.index(key); }

private:
    layout::LayoutLoader loader_;
    layout::LayoutEngine engine_;
    layout::DataModel model_;
    FocusManager focus_;
    bool ok_ = false;
    float reload_timer_ = 0.f;
};

}  // namespace burpos
