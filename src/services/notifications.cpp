#include "services/notifications.hpp"

#include <algorithm>

#include "interface/widgets.hpp"

namespace {
constexpr float kToastLife = 4.0f;
constexpr size_t kMaxHistory = 50;
}

void NotificationManager::push(const std::string& title, const std::string& body) {
    Notification n{title, body, std::time(nullptr), false};
    history_.insert(history_.begin(), n);
    if (history_.size() > kMaxHistory) history_.pop_back();
    if (toasts_) toasts_queue_.push_back({n, 0.f});
    if (toasts_queue_.size() > 3) toasts_queue_.pop_front();
}

void NotificationManager::update(float dt) {
    for (auto& t : toasts_queue_) t.age += dt;
    while (!toasts_queue_.empty() && toasts_queue_.front().age > kToastLife)
        toasts_queue_.pop_front();
}

int NotificationManager::unread() const {
    return static_cast<int>(std::count_if(history_.begin(), history_.end(),
                                          [](const Notification& n) { return !n.read; }));
}

void NotificationManager::mark_all_read() {
    for (auto& n : history_) n.read = true;
}

void NotificationManager::clear() {
    history_.clear();
    toasts_queue_.clear();
}

void NotificationManager::draw(Renderer& r) {
    using ui::Color;
    float y = 120.f;
    for (const auto& t : toasts_queue_) {
        // entra deslizando, sai com fade
        const float in = ui::ease_out_cubic(ui::ramp(t.age, 0.f, 0.35f));
        const float out = 1.f - ui::ramp(t.age, kToastLife - 0.4f, kToastLife);
        const float a = in * out;
        const float w = 430.f, h = t.n.body.empty() ? 70.f : 96.f;
        const float x = r.width() - w - 48.f + (1.f - in) * 60.f;
        r.shadow(x, y, w, h, 20.f, 26.f, ui::fade(Color{0, 0, 0, 140}, a), 8.f);
        r.glass(x, y, w, h, 20.f, ui::fade(Color{26, 34, 50, 225}, a), a, true);
        r.circle(x + 34.f, y + 35.f, 7.f, ui::fade(Color{90, 170, 255, 255}, a));
        r.text(t.n.title, 22.f, ui::fade(uiw::kText, a), x + 58.f, y + 35.f, ui::Anchor::ML, true,
               uiw::fit_scale(r, t.n.title, 22.f, true, w - 82.f));
        if (!t.n.body.empty())
            r.text(t.n.body, 19.f, ui::fade(uiw::kDim, a), x + 58.f, y + 68.f, ui::Anchor::ML, false,
                   uiw::fit_scale(r, t.n.body, 19.f, false, w - 82.f));
        y += h + 12.f;
    }
}
