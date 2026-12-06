#include "interface/xml_screen.hpp"

#include "interface/theme/theme_manager.hpp"

namespace burpos {

bool XmlScreen::load(const std::string& path) {
    ok_ = loader_.load(path);
    if (ok_) focus_.rebuild(loader_.root(), model_);
    return ok_;
}

void XmlScreen::refresh() {
    if (ok_) focus_.rebuild(loader_.root(), model_);
}

std::string XmlScreen::handle(InputAction action) {
    if (!ok_) return action == InputAction::BACK ? "back" : std::string{};
    return focus_.handle(action, model_);
}

void XmlScreen::update(float dt) {
    // Recarga automatica: editar o XML/tema com o shell aberto atualiza a tela.
    reload_timer_ += dt;
    if (reload_timer_ >= 0.5f) {
        reload_timer_ = 0.f;
        auto& theme = ThemeManager::instance();
        if (!theme.path().empty()) theme.load(theme.path());
        if (loader_.reload_if_changed()) ok_ = true;
        if (ok_) focus_.rebuild(loader_.root(), model_);
    }
    if (ok_) focus_.update(dt);
}

void XmlScreen::draw(Renderer& renderer) {
    if (!ok_) {
        renderer.clear({16, 20, 30, 255});
        renderer.text("Erro no layout: " + loader_.path(), 26.f, {255, 150, 150, 255}, 60.f, 80.f);
        renderer.text(loader_.error(), 20.f, {220, 220, 230, 255}, 60.f, 124.f);
        return;
    }
    engine_.render(renderer, loader_.root(), model_, focus_.view());
}

}  // namespace burpos
