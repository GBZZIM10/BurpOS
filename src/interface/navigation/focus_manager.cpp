#include "interface/navigation/focus_manager.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "interface/ui.hpp"

namespace burpos {

using layout::LayoutEngine;

void FocusManager::rebuild(const layout::Node& root, const layout::DataModel& model) {
    groups_.clear();
    LayoutEngine::collect_groups(root, model, groups_);

    tabs_key_.clear();
    for (const auto& g : groups_)
        if (g.node->tabs) { tabs_key_ = g.key; break; }

    // Descarta memoria de grupos que sumiram.
    for (auto it = view_.index.begin(); it != view_.index.end();)
        it = find(it->first) ? std::next(it) : view_.index.erase(it);

    clamp_all();
    if (!find(view_.focused)) view_.focused = groups_.empty() ? std::string{} : groups_.front().key;
}

void FocusManager::clamp_all() {
    for (const auto& g : groups_) {
        int& i = view_.index[g.key];
        i = std::clamp(i, 0, std::max(0, g.count - 1));
    }
}

const FocusManager::Group* FocusManager::find(const std::string& key) const {
    for (const auto& g : groups_)
        if (g.key == key) return &g;
    return nullptr;
}

const FocusManager::Group* FocusManager::current() const { return find(view_.focused); }

void FocusManager::focus(const std::string& key) {
    if (find(key)) view_.focused = key;
}

void FocusManager::select(const std::string& key, int idx) {
    if (const Group* g = find(key)) view_.index[key] = std::clamp(idx, 0, std::max(0, g->count - 1));
}

int FocusManager::index(const std::string& key) const {
    auto it = view_.index.find(key);
    return it == view_.index.end() ? 0 : it->second;
}

// Escolhe o grupo mais proximo na direcao pedida, usando as areas do ultimo frame.
bool FocusManager::move_focus(InputAction dir) {
    const Group* cur = current();
    if (!cur) return false;
    auto cb = view_.boxes.find(cur->key);
    if (cb == view_.boxes.end()) return false;

    const auto& a = cb->second;
    const float ax = a.x + a.w * 0.5f, ay = a.y + a.h * 0.5f;
    const Group* best = nullptr;
    float best_score = std::numeric_limits<float>::max();

    for (const auto& g : groups_) {
        if (g.key == cur->key) continue;
        auto bb = view_.boxes.find(g.key);
        if (bb == view_.boxes.end()) continue;
        const auto& b = bb->second;
        const float dx = b.x + b.w * 0.5f - ax, dy = b.y + b.h * 0.5f - ay;

        float primary, secondary;
        switch (dir) {
            case InputAction::UP: primary = -dy; secondary = std::fabs(dx); break;
            case InputAction::DOWN: primary = dy; secondary = std::fabs(dx); break;
            case InputAction::LEFT: primary = -dx; secondary = std::fabs(dy); break;
            default: primary = dx; secondary = std::fabs(dy); break;
        }
        if (primary <= 1.f) continue;  // nao esta nessa direcao
        const float score = primary + secondary * 2.f;
        if (score < best_score) { best_score = score; best = &g; }
    }
    if (!best) return false;
    view_.focused = best->key;
    return true;
}

// Move o item dentro de um grupo. Devolve false se bateu na borda.
bool FocusManager::step(const Group& g, InputAction dir, const layout::DataModel& model, std::string& cmd) {
    int& idx = view_.index[g.key];
    int next = idx;

    if (g.grid) {
        const int cols = std::max(1, g.columns);
        switch (dir) {
            case InputAction::LEFT: if (idx % cols > 0) next = idx - 1; break;
            case InputAction::RIGHT: if (idx % cols < cols - 1 && idx + 1 < g.count) next = idx + 1; break;
            case InputAction::UP: if (idx - cols >= 0) next = idx - cols; break;
            case InputAction::DOWN: if (idx + cols < g.count) next = idx + cols; break;
            default: break;
        }
    } else if (g.vertical) {
        if (dir == InputAction::UP && idx > 0) next = idx - 1;
        else if (dir == InputAction::DOWN && idx + 1 < g.count) next = idx + 1;
    } else {
        if (dir == InputAction::LEFT && idx > 0) next = idx - 1;
        else if (dir == InputAction::RIGHT && idx + 1 < g.count) next = idx + 1;
    }

    if (next == idx) return false;
    idx = next;
    cmd = LayoutEngine::item_command(g, idx, model, 2);
    return true;
}

std::string FocusManager::handle(InputAction action, const layout::DataModel& model) {
    const Group* g = current();
    if (!g) return action == InputAction::BACK ? "back" : std::string{};

    std::string cmd;
    switch (action) {
        case InputAction::UP:
        case InputAction::DOWN:
        case InputAction::LEFT:
        case InputAction::RIGHT:
            if (!step(*g, action, model, cmd)) {
                // trap="true" (ex.: janelas modais) impede o foco de sair do grupo
                if (!g->node->attributes.count("trap")) move_focus(action);
            }
            return cmd;

        case InputAction::CONFIRM:
            return LayoutEngine::item_command(*g, index(g->key), model, 0);

        case InputAction::OPTIONS:
        case InputAction::TRIANGLE:
            return LayoutEngine::item_command(*g, index(g->key), model, 1);

        case InputAction::L1:
        case InputAction::R1: {
            const Group* t = find(tabs_key_);
            if (!t) return {};
            const bool prev = action == InputAction::L1;
            const InputAction dir = t->vertical ? (prev ? InputAction::UP : InputAction::DOWN)
                                                : (prev ? InputAction::LEFT : InputAction::RIGHT);
            step(*t, dir, model, cmd);
            return cmd;
        }

        case InputAction::BACK:
            return "back";

        default:
            return {};
    }
}

void FocusManager::update(float dt) {
    view_.time += dt;
    for (const auto& g : groups_) {
        const int idx = index(g.key);
        float& s = view_.scroll[g.key];
        float target = static_cast<float>(idx);
        if (g.node->type != layout::ElementType::Carousel) {
            // listas/grades: mantem a linha selecionada dentro da area visivel
            const int per = g.grid ? std::max(1, g.columns) : 1;
            const float row = static_cast<float>(idx / per);
            auto vis = view_.visible.find(g.key);
            const float visible = static_cast<float>(vis == view_.visible.end() ? 1 : vis->second);
            if (row < s) target = row;
            else if (row > s + visible - 1.f) target = row - visible + 1.f;
            else target = s;
            target = std::max(0.f, target);
        }
        s += (target - s) * (1.f - std::exp(-14.f * dt));
        if (std::fabs(target - s) < 0.001f) s = target;
    }
}

}  // namespace burpos
