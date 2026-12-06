#pragma once
// notifications.hpp - fila de toasts + historico (central de notificacoes).

#include <ctime>
#include <deque>
#include <string>
#include <vector>

#include "interface/renderer.hpp"

struct Notification {
    std::string title;
    std::string body;
    std::time_t when = 0;
    bool read = false;
};

class NotificationManager {
public:
    void push(const std::string& title, const std::string& body = {});
    void update(float dt);
    void draw(Renderer& r);  // toast no canto superior direito

    bool toasts_enabled() const { return toasts_; }
    void set_toasts_enabled(bool v) { toasts_ = v; }

    const std::vector<Notification>& history() const { return history_; }
    int unread() const;
    void mark_all_read();
    void clear();

private:
    struct Toast {
        Notification n;
        float age = 0.f;
    };
    std::vector<Notification> history_;
    std::deque<Toast> toasts_queue_;
    bool toasts_ = true;
};
