#include "screens.hpp"
#include "services/language.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

using namespace ui;

namespace {

constexpr float kBarStart = 2.8f;
constexpr float kBarDur = 3.2f;

const Color kText{240, 244, 255, 255};
const Color kDim{160, 170, 195, 255};
const Color kAccent{90, 170, 255, 255};
const Color kPanel{255, 255, 255, 26};

float burpos_lerp(float a, float b, float t) {
    return a + (b - a) * t;
}

std::string num(double value, int digits = 1) {
    char buffer[48];
    std::snprintf(buffer, sizeof buffer, "%.*f", digits, value);
    return buffer;
}

std::string inum(long long value) {
    return std::to_string(value);
}

void draw_bar(Renderer& renderer, float x, float y, float w, float h,
              float percentage, Color color) {
    percentage = std::clamp(percentage, 0.f, 100.f) / 100.f;
    renderer.rrect(x, y, w, h, h * 0.5f, Color{255, 255, 255, 30});
    if (percentage > 0.f) {
        renderer.rrect(x, y, std::max(1.f, w * percentage), h, h * 0.5f, color);
    }
}

void draw_panel(Renderer& renderer, float x, float y, float w, float h) {
    renderer.shadow(x, y, w, h, 28.f, 36.f, Color{0, 0, 0, 255}, 10.f);
    renderer.glass(x, y, w, h, 28.f, kPanel, 1.f, true);
}

std::string first_character(const std::string& value) {
    if (value.empty()) return "?";
    size_t length = 1;
    while (length < value.size() &&
           (static_cast<unsigned char>(value[length]) & 0xC0) == 0x80) {
        ++length;
    }
    return value.substr(0, length);
}

} 

void BootScreen::update(float dt) {
    t_ += dt;
    if (t_ >= kBarStart) {
        prog_ = std::min(1.f, (t_ - kBarStart) / kBarDur);
    }
    if (prog_ >= 1.f) hold_ += dt;
}

void BootScreen::skip() {
    if (t_ < kBarStart) t_ = kBarStart;
    else t_ = kBarStart + kBarDur;
}

void BootScreen::draw(Renderer& renderer) {
    const float w = renderer.width();
    const float h = renderer.height();
    const float center_x = w * 0.5f;
    const float center_y = h * 0.5f;

    renderer.clear(Color{0, 0, 0, 255});

    const float a = uiw::smooth(t_ / 1.f);
    const float move = uiw::smooth((t_ - 1.9f) / 0.9f);
    const float logo_size = 120.f;
    const float logo_width = renderer.text_width("BurpTex 1", logo_size, true);

    renderer.glow(center_x, center_y, std::min(520.f, w * 0.36f),
                  fade(kAccent, 0.35f * a * (1.f - move)));

    const float logo_x = burpos_lerp(
        center_x - logo_width * 0.5f,
        std::max(48.f, w * 0.04f),
        move
    );

    const float logo_y = burpos_lerp(center_y, h * 0.065f, move);

    const float logo_scale = burpos_lerp(1.f, 44.f / logo_size, move);
    renderer.text("BurpTex 1", logo_size, fade(kText, a), logo_x, logo_y,
                  Anchor::ML, true, logo_scale);

    if (t_ >= 2.5f) {
        const float fade_alpha = uiw::smooth((t_ - 2.5f) / 0.5f);
        const bool complete = prog_ >= 1.f;
        const float bar_width = std::min(700.f, w - 100.f);
        const float bar_x = (w - bar_width) * 0.5f;
        const float bar_y = h * 0.61f;

        renderer.text(complete ? "System started" : "Booting BurpTex 1...",
                      34.f, fade(kText, fade_alpha), center_x, h * 0.55f, Anchor::MC);
        renderer.rrect(bar_x, bar_y, bar_width, 10.f, 5.f,
                       fade(Color{255, 255, 255, 40}, fade_alpha));
        if (prog_ > 0.f) {
            renderer.rrect(bar_x, bar_y, std::max(10.f, bar_width * uiw::smooth(prog_)),
                           10.f, 5.f, fade(kAccent, fade_alpha));
        }
        renderer.text(inum(static_cast<int>(uiw::smooth(prog_) * 100.f + 0.5f)) + "%",
                      30.f, fade(kDim, fade_alpha), center_x, bar_y + 55.f, Anchor::MC);
    }
}

ProfileScreen::ProfileScreen() {
    store_.load();
    if (store_.profiles.empty()) {
        store_.profiles.push_back({"Player", 0});
        store_.last = 0;
        store_.save();
    }
    sel_ = std::clamp(store_.last, 0, static_cast<int>(store_.profiles.size()) - 1);
}

void ProfileScreen::reopen() {
    chosen_ = false;
    mode_ = Mode::Browse;
    menu_sel_ = 0;
    confirm_yes_ = false;
    if (store_.profiles.empty()) {
        store_.profiles.push_back({"Player", 0});
        store_.last = 0;
        store_.save();
    }
    sel_ = std::clamp(store_.last, 0, static_cast<int>(store_.profiles.size()) - 1);
    scales_.clear();
}

Profile ProfileScreen::take_chosen() {
    if (store_.profiles.empty()) {
        store_.profiles.push_back({"Player", 0});
    }
    sel_ = std::clamp(sel_, 0, static_cast<int>(store_.profiles.size()) - 1);
    store_.last = sel_;
    store_.save();
    chosen_ = false;
    return store_.profiles[sel_];
}

void ProfileScreen::handle(InputAction action) {
    if (kb_.active()) {
        const VKeyboard::Result result = kb_.handle(action);
        if (result == VKeyboard::Result::Done) {
            const std::string name = ProfileStore::clean_name(kb_.text());
            if (!name.empty()) {
                if (kb_purpose_ == KbPurpose::Add &&
                    static_cast<int>(store_.profiles.size()) < ProfileStore::kMax) {
                    const int avatar = static_cast<int>(store_.profiles.size());
                    store_.profiles.push_back({name, avatar});
                    sel_ = static_cast<int>(store_.profiles.size()) - 1;
                } else if (kb_purpose_ == KbPurpose::Rename &&
                           sel_ >= 0 &&
                           sel_ < static_cast<int>(store_.profiles.size())) {
                    store_.profiles[sel_].name = name;
                }
                store_.save();
            }
            mode_ = Mode::Browse;
        } else if (result == VKeyboard::Result::Cancelled) {
            mode_ = Mode::Browse;
        }
        return;
    }

    switch (mode_) {
        case Mode::Browse: {
            const int count = slot_count();
            if (action == InputAction::LEFT) {
                sel_ = std::max(0, sel_ - 1);
            } else if (action == InputAction::RIGHT) {
                sel_ = std::min(count - 1, sel_ + 1);
            } else if (action == InputAction::BACK ||
                       action == InputAction::TOGGLE_OVERLAY) {
                if (!store_.profiles.empty()) {
                    mode_ = Mode::Menu;
                    menu_sel_ = 0;
                }
            } else if (action == InputAction::CONFIRM) {
                if (sel_ >= static_cast<int>(store_.profiles.size())) {
                    if (static_cast<int>(store_.profiles.size()) < ProfileStore::kMax) {
                        kb_purpose_ = KbPurpose::Add;
                        kb_.open("Name of the new profile");
                    }
                } else {
                    store_.last = sel_;
                    store_.save();
                    chosen_ = true;
                }
            }
            break;
        }

        case Mode::Menu:
            if (action == InputAction::UP) {
                menu_sel_ = (menu_sel_ + 3) % 4;
            } else if (action == InputAction::DOWN) {
                menu_sel_ = (menu_sel_ + 1) % 4;
            } else if (action == InputAction::BACK) {
                mode_ = Mode::Browse;
            } else if (action == InputAction::CONFIRM) {
                if (menu_sel_ == 0) {
                    if (sel_ >= 0 && sel_ < static_cast<int>(store_.profiles.size())) {
                        kb_purpose_ = KbPurpose::Rename;
                        kb_.open("Rename profile", store_.profiles[sel_].name);
                    }
                    mode_ = Mode::Browse;
                } else if (menu_sel_ == 1) {
                    if (sel_ >= 0 && sel_ < static_cast<int>(store_.profiles.size())) {
                        store_.profiles[sel_].avatar = (store_.profiles[sel_].avatar + 1) % 8;
                        store_.save();
                    }
                } else if (menu_sel_ == 2) {
                    if (store_.profiles.size() > 1) {
                        mode_ = Mode::ConfirmDelete;
                        confirm_yes_ = false;
                    } else {
                        mode_ = Mode::Browse;
                    }
                } else {
                    mode_ = Mode::Browse;
                }
            }
            break;

        case Mode::ConfirmDelete:
            if (action == InputAction::LEFT || action == InputAction::RIGHT ||
                action == InputAction::UP || action == InputAction::DOWN) {
                confirm_yes_ = !confirm_yes_;
            } else if (action == InputAction::BACK) {
                mode_ = Mode::Browse;
            } else if (action == InputAction::CONFIRM) {
                if (confirm_yes_ && store_.profiles.size() > 1 &&
                    sel_ >= 0 && sel_ < static_cast<int>(store_.profiles.size())) {
                    store_.profiles.erase(store_.profiles.begin() + sel_);
                    sel_ = std::clamp(sel_, 0, static_cast<int>(store_.profiles.size()) - 1);
                    store_.last = std::clamp(store_.last, 0,
                                              static_cast<int>(store_.profiles.size()) - 1);
                    store_.save();
                }
                mode_ = Mode::Browse;
            }
            break;
    }
}

void ProfileScreen::update(float dt) {
    t_ += dt;
    kb_.update(dt);

    const int count = slot_count();
    scales_.resize(std::max(1, count), 1.f);
    const float amount = 1.f - std::exp(-14.f * std::max(0.f, dt));
    for (int i = 0; i < count; ++i) {
        const float target = (i == sel_) ? 1.15f : 1.f;
        scales_[i] += (target - scales_[i]) * amount;
    }
}

void ProfileScreen::draw(Renderer& renderer) {
    const float w = renderer.width();
    const float h = renderer.height();
    const int profile_count = static_cast<int>(store_.profiles.size());
    const int count = slot_count();
    const float margin = std::min(100.f, w * 0.07f);
    const float spacing = count > 1
        ? std::min(330.f, (w - margin * 2.f) / static_cast<float>(count - 1))
        : 0.f;
    const float avatar_scale = count > 1 ? std::min(1.f, spacing / 235.f) : 1.f;
    const float center_y = h * 0.46f;
    const float start_x = w * 0.5f - (count - 1) * spacing * 0.5f;

    renderer.text("Who's playing?", 56.f, kText, w * 0.5f, h * 0.22f,
                  Anchor::MC, true,
                  uiw::fit_scale(renderer, "Who's playing?", 56.f, true, w - 80.f));

    for (int i = 0; i < count; ++i) {
        const float cx = count > 1 ? start_x + i * spacing : w * 0.5f;
        const float animation = (i < static_cast<int>(scales_.size())) ? scales_[i] : 1.f;
        const float scale = avatar_scale * animation;
        const float radius = 96.f * scale;
        const bool selected = (i == sel_);

        if (i < profile_count) {
            const Profile& profile = store_.profiles[i];
            const Color color = uiw::avatar_color(profile.avatar);
            if (selected) renderer.glow(cx, center_y, radius * 2.6f, fade(color, 0.42f));
            renderer.shadow(cx - radius, center_y - radius, radius * 2.f, radius * 2.f,
                            radius, 28.f, Color{0, 0, 0, 255}, 9.f);
            renderer.circle(cx, center_y, radius, color);
            renderer.text(first_character(profile.name), 92.f, kText, cx, center_y,
                          Anchor::MC, true, scale);
            renderer.text(profile.name, 30.f, selected ? kText : kDim,
                          cx, center_y + radius + 48.f, Anchor::MC, selected,
                          uiw::fit_scale(renderer, profile.name, 30.f, selected,
                                         std::max(80.f, spacing - 16.f)));
        } else {
            if (selected) renderer.glow(cx, center_y, radius * 2.4f, fade(kAccent, 0.3f));
            renderer.rrect(cx - radius, center_y - radius, radius * 2.f, radius * 2.f,
                           radius, Color{255, 255, 255, 18});
            renderer.rrect_outline(cx - radius, center_y - radius, radius * 2.f,
                                   radius * 2.f, radius, 3.f, Color{255, 255, 255, 110});
            renderer.text("+", 108.f, kText, cx, center_y - 5.f, Anchor::MC, false, scale);
            renderer.text("New profile", 30.f, selected ? kText : kDim,
                          cx, center_y + radius + 48.f, Anchor::MC, selected);
        }

        if (selected) {
            renderer.rrect_outline(cx - radius - 12.f, center_y - radius - 12.f,
                                   radius * 2.f + 24.f, radius * 2.f + 24.f,
                                   radius + 12.f, 4.f, kText);
        }
    }

    renderer.text("A & D: Arrows    Enter: confirm    Backspace: options",
                  24.f, kDim, w * 0.5f, h - 58.f, Anchor::MC);

    if (mode_ == Mode::Menu) {
        const float panel_w = 440.f;
        const float panel_h = 360.f;
        const float x = (w - panel_w) * 0.5f;
        const float y = (h - panel_h) * 0.5f;
        draw_panel(renderer, x, y, panel_w, panel_h);
        renderer.text("PROFILE OPTIONS", 26.f, kDim, w * 0.5f, y + 42.f, Anchor::MC, true);
        const char* options[] = {"Rename", "Change avatar", "Delete", "To close"};
        for (int i = 0; i < 4; ++i) {
            const float row_y = y + 78.f + i * 62.f;
            if (i == menu_sel_) {
                renderer.rrect(x + 24.f, row_y - 25.f, panel_w - 48.f, 50.f,
                               14.f, Color{90, 170, 255, 60});
            }
            renderer.text(options[i], 28.f, i == menu_sel_ ? kText : kDim,
                          w * 0.5f, row_y, Anchor::MC, i == menu_sel_);
        }
    } else if (mode_ == Mode::ConfirmDelete) {
        const float panel_w = 520.f;
        const float panel_h = 220.f;
        const float x = (w - panel_w) * 0.5f;
        const float y = (h - panel_h) * 0.5f;
        draw_panel(renderer, x, y, panel_w, panel_h);
        renderer.text("Delete this profile?", 30.f, kText, w * 0.5f, y + 54.f, Anchor::MC, true);
        const char* choices[] = {"No", "Yes"};
        for (int i = 0; i < 2; ++i) {
            const float bx = w * 0.5f - 100.f + i * 200.f;
            const bool selected = (confirm_yes_ == (i == 1));
            renderer.rrect(bx - 65.f, y + 112.f, 130.f, 52.f, 14.f,
                           selected ? Color{90, 170, 255, 90} : Color{255, 255, 255, 18});
            renderer.text(choices[i], 27.f, selected ? kText : kDim,
                          bx, y + 138.f, Anchor::MC, selected);
        }
    }

    if (kb_.active()) kb_.draw(renderer);
}

void ShellScreens::set_apps(const std::vector<AppEntry>* apps) {
    apps_ = apps;
    if (app_count() <= 0) {
        home_sel_ = 0;
        pos_ = 0.f;
        art_prev_.clear();
        art_cur_.clear();
        art_fade_ = 1.f;
        return;
    }

    home_sel_ = std::clamp(home_sel_, 0, app_count() - 1);
    pos_ = static_cast<float>(home_sel_);
    art_cur_ = current_art();
    art_prev_.clear();
    art_fade_ = 1.f;
}

HomeEvent ShellScreens::home_handle(InputAction action) {
    if (app_count() <= 0) return HomeEvent::None;

    if (action == InputAction::LEFT) {
        home_sel_ = std::max(0, home_sel_ - 1);
        info_a_ = 0.f;
    } else if (action == InputAction::RIGHT) {
        home_sel_ = std::min(app_count() - 1, home_sel_ + 1);
        info_a_ = 0.f;
    } else if (action == InputAction::CONFIRM) {
        return HomeEvent::Launch;
    }

    return HomeEvent::None;
}

void ShellScreens::update(float dt, int menu_index) {
    const float safe_dt = std::max(0.f, dt);
    t_ += safe_dt;
    sel_anim_ += (static_cast<float>(menu_index) - sel_anim_) *
                 (1.f - std::exp(-12.f * safe_dt));

    pos_ += (static_cast<float>(home_sel_) - pos_) *
            (1.f - std::exp(-10.f * safe_dt));
    info_a_ += (1.f - info_a_) * (1.f - std::exp(-5.f * safe_dt));
    tile_focus_ += ((bar_focus_ ? 0.f : 1.f) - tile_focus_) *
                   (1.f - std::exp(-12.f * safe_dt));

    const std::string next_art = current_art();
    if (next_art != art_cur_) {
        art_prev_ = art_cur_;
        art_cur_ = next_art;
        art_fade_ = 0.f;
    } else {
        art_fade_ = std::min(1.f, art_fade_ + safe_dt * 2.5f);
    }
}

void ShellScreens::background(Renderer& renderer, bool with_art) {
    const float w = renderer.width();
    const float h = renderer.height();

    // PS5-inspired architectural environment: cool graphite walls, a distant
    // horizon and a restrained blue light source. Everything is drawn with
    // SDL primitives so no new runtime assets or dependencies are required.
    renderer.gradient(0.f, 0.f, w, h, Color{83, 88, 98, 255}, Color{28, 33, 43, 255});
    if (with_art) {
        draw_art(renderer);
        renderer.capture_blur();
        return;
    }

    const float source_x = w * 0.53f;
    const float source_y = h * 0.19f;
    renderer.gradient(0.f, h * 0.57f, w, h * 0.43f,
                      Color{47, 53, 63, 255}, Color{18, 22, 30, 255});

    // Large, subtle wall planes and architectural seams.
    renderer.rect(0.f, 0.f, w * 0.19f, h * 0.58f, Color{0, 0, 0, 16});
    renderer.rect(w * 0.81f, 0.f, w * 0.19f, h * 0.58f, Color{0, 0, 0, 19});
    renderer.rect(0.f, h * 0.565f, w, 2.f, Color{205, 215, 230, 24});
    renderer.rect(w * 0.19f, 0.f, 2.f, h * 0.57f, Color{220, 228, 240, 13});
    renderer.rect(w * 0.81f, 0.f, 2.f, h * 0.57f, Color{220, 228, 240, 13});

    // Blue solar rays converge at the luminous opening. A small number of
    // broad ribbons keeps the effect inexpensive on integrated graphics.
    const float pulse = 0.92f + 0.08f * std::sin(t_ * 0.45f);
    renderer.glow(source_x, source_y, std::min(w * 0.34f, h * 0.72f),
                  Color{65, 150, 255, static_cast<Uint8>(42.f * pulse)});
    renderer.glow(source_x, source_y, std::min(w * 0.13f, h * 0.28f),
                  Color{130, 195, 255, 45});

    const std::vector<Vec2> left_ray{{source_x, source_y}, {w * 0.40f, h * 0.31f}, {w * 0.05f, h * 0.72f}};
    const std::vector<Vec2> center_ray{{source_x, source_y}, {w * 0.51f, h * 0.40f}, {w * 0.48f, h * 0.78f}};
    const std::vector<Vec2> right_ray{{source_x, source_y}, {w * 0.66f, h * 0.32f}, {w * 0.96f, h * 0.70f}};
    renderer.ribbon(left_ray, h * 0.105f, Color{85, 165, 255, 20});
    renderer.ribbon(center_ray, h * 0.075f, Color{115, 185, 255, 19});
    renderer.ribbon(right_ray, h * 0.105f, Color{85, 165, 255, 18});

    // Floor perspective lines create room depth without a texture or shader.
    for (int i = 0; i < 7; ++i) {
        const float x = w * (0.08f + i * 0.14f);
        std::vector<Vec2> line{{source_x, h * 0.57f}, {x, h}};
        renderer.ribbon(line, 1.2f, Color{190, 205, 225, 12});
    }
    for (int i = 1; i <= 4; ++i) {
        const float y = h * (0.57f + i * 0.105f);
        renderer.rect(0.f, y, w, 1.f, Color{190, 205, 225, 10});
    }
    renderer.capture_blur();
}

void ShellScreens::header(Renderer& renderer, const Profile* profile) {
    const float w = renderer.width();
    const float top = renderer.height() * 0.065f;
    const float left = std::max(48.f, w * 0.04f);

    renderer.text("BurpOS", 120.f, kText, left, top, Anchor::ML, true, 44.f / 120.f);

    float right = w - left;
    if (profile) {
        const float avatar_x = right - 28.f;
        renderer.circle(avatar_x, top, 28.f, uiw::avatar_color(profile->avatar));
        renderer.text(first_character(profile->name), 28.f, kText,
                      avatar_x, top, Anchor::MC, true);
        const float name_width = std::min(renderer.text_width(profile->name, 28.f), w * 0.20f);
        renderer.text(profile->name, 28.f, kText, avatar_x - 48.f, top, Anchor::MR,
                      false, uiw::fit_scale(renderer, profile->name, 28.f, false, name_width));
        right = avatar_x - name_width - 64.f;
    }

    const std::time_t now = std::time(nullptr);
    char time_text[16]{};
    if (const std::tm* local = std::localtime(&now)) {
        std::strftime(time_text, sizeof time_text, "%H:%M", local);
    }
    renderer.text(time_text, 28.f, kDim, right, top, Anchor::MR);
}

void ShellScreens::top_bar(Renderer& renderer) {
    const float w = renderer.width();
    const float y = renderer.height() * 0.16f;
    const char* labels[] = {"Hardware", "Settings", "Profiles", "Shut off"};
    const float panel_w = std::min(760.f, w - 80.f);
    const float panel_h = 58.f;
    const float x = (w - panel_w) * 0.5f;

    renderer.glass(x, y, panel_w, panel_h, 22.f,
                   Color{20, 26, 50, 150}, 0.95f, bar_focus_);

    const float cell_w = panel_w / 4.f;
    for (int i = 0; i < 4; ++i) {
        const float cx = x + cell_w * (i + 0.5f);
        if (bar_focus_ && bar_sel_ == i) {
            renderer.rrect(x + i * cell_w + 5.f, y + 5.f, cell_w - 10.f,
                           panel_h - 10.f, 16.f, Color{90, 170, 255, 75});
        }
        renderer.text(labels[i], 22.f, (bar_focus_ && bar_sel_ == i) ? kText : kDim,
                      cx, y + panel_h * 0.5f, Anchor::MC, bar_focus_ && bar_sel_ == i,
                      uiw::fit_scale(renderer, labels[i], 22.f, false, cell_w - 20.f));
    }
}

std::string ShellScreens::current_art() const {
    if (!apps_ || home_sel_ < 0 || home_sel_ >= static_cast<int>(apps_->size())) return {};
    return (*apps_)[home_sel_].art;
}

void ShellScreens::draw_art(Renderer& renderer) {
    const float w = renderer.width();
    const float h = renderer.height();

    if (!art_prev_.empty() && art_fade_ < 1.f) {
        renderer.image(renderer.load_image(art_prev_), 0.f, 0.f, w, h,
                       0.f, 1.f - art_fade_, 0.12f, true);
    }
    if (!art_cur_.empty()) {
        renderer.image(renderer.load_image(art_cur_), 0.f, 0.f, w, h,
                       0.f, art_prev_.empty() ? 1.f : art_fade_, 0.12f, true);
    }

    renderer.rect(0.f, 0.f, w, h, Color{0, 0, 0, 82});
    renderer.rect(0.f, h * 0.52f, w * 0.68f, h * 0.48f, Color{0, 0, 0, 58});
}

void ShellScreens::home(Renderer& renderer) {
    const float w = renderer.width();
    const float h = renderer.height();
    const int count = app_count();

    if (count <= 0) {
        uiw::text_s(renderer, "No games found", 42.f, kText,
                    w * 0.085f, h * 0.70f, Anchor::ML, true);
        return;
    }

    const AppEntry& app = (*apps_)[std::clamp(home_sel_, 0, count - 1)];
    const float left = std::max(76.f, w * 0.085f);
    const float title_y = h * 0.685f;
    const float title_size = std::clamp(h * 0.078f, 48.f, 76.f);
    const float max_text_w = w * 0.62f;

    uiw::text_s(renderer, app.name, title_size, kText, left, title_y, Anchor::ML, true,
                uiw::fit_scale(renderer, app.name, title_size, true, max_text_w));

    const float desc_size = std::clamp(h * 0.029f, 20.f, 28.f);
    const auto description_lines = uiw::wrap_text(renderer, app.description, desc_size,
                                                   max_text_w, 2);
    for (size_t i = 0; i < description_lines.size(); ++i) {
        uiw::text_s(renderer, description_lines[i], desc_size, Color{232, 235, 244, 245},
                    left, title_y + 58.f + static_cast<float>(i) * (desc_size + 10.f),
                    Anchor::ML, false);
    }

    const float button_w = std::clamp(w * 0.15f, 172.f, 220.f);
    const float button_h = std::clamp(h * 0.075f, 58.f, 70.f);
    const float button_x = left;
    const float button_y = h * 0.835f;

    renderer.shadow(button_x, button_y, button_w, button_h, 12.f, 18.f,
                    Color{0, 0, 0, 190}, 5.f);
    renderer.rrect(button_x, button_y, button_w, button_h, 12.f,
                   Color{242, 244, 248, 238});
    renderer.rrect_outline(button_x, button_y, button_w, button_h, 12.f,
                           1.5f, Color{255, 255, 255, 240});
    renderer.text("PLAY", 27.f, Color{20, 24, 34, 255},
                  button_x + button_w * 0.5f, button_y + button_h * 0.5f,
                  Anchor::MC, true);
}

void ShellScreens::list(Renderer& renderer, const std::string& title,
                        const std::vector<ListItem>& items, float y, float w) {
    if (items.empty()) return;

    const float screen_w = renderer.width();
    const float screen_h = renderer.height();
    const float panel_w = std::min(std::max(620.f, w), screen_w - 120.f);
    const float row_h = std::min(78.f, std::max(62.f, screen_h * 0.082f));
    const float header_h = 92.f;
    const float x = (screen_w - panel_w) * 0.5f;
    const float total_h = header_h + row_h * static_cast<float>(items.size());
    const float top = std::clamp(y, 34.f, std::max(34.f, screen_h - total_h - 34.f));

    renderer.text(title, 38.f, kText, x + 12.f, top + 12.f, Anchor::ML, true,
                  uiw::fit_scale(renderer, title, 38.f, true, panel_w - 24.f));
    renderer.rect(x + 12.f, top + header_h - 8.f, panel_w - 24.f, 1.f,
                  Color{225, 233, 245, 38});

    for (size_t i = 0; i < items.size(); ++i) {
        const float row_y = top + header_h + static_cast<float>(i) * row_h;
        const float cy = row_y + row_h * 0.5f;
        const bool selected = static_cast<int>(i) == static_cast<int>(std::lround(sel_anim_));
        if (selected) {
            renderer.rrect(x + 2.f, row_y + 5.f, panel_w - 4.f, row_h - 10.f,
                           10.f, Color{75, 150, 245, 38});
            renderer.rect(x + 2.f, row_y + 13.f, 3.f, row_h - 26.f,
                          Color{105, 180, 255, 230});
        }
        renderer.text(items[i].label, 28.f, selected ? kText : Color{220, 225, 235, 245},
                      x + 30.f, cy, Anchor::ML, selected,
                      uiw::fit_scale(renderer, items[i].label, 28.f, selected, panel_w * 0.60f));
        if (!items[i].value.empty()) {
            renderer.text(items[i].value, 25.f, kDim, x + panel_w - 26.f, cy,
                          Anchor::MR, false,
                          uiw::fit_scale(renderer, items[i].value, 25.f, false, panel_w * 0.30f));
        }
        // Separators are only drawn between rows, never before the first or after the last.
        if (i + 1 < items.size()) {
            renderer.rect(x + 28.f, row_y + row_h - 1.f, panel_w - 56.f, 1.f,
                          Color{225, 233, 245, 25});
        }
    }
}

void ShellScreens::hardware(Renderer& renderer, const CpuStatus& cpu, const MemoryStatus& mem) {
    const float w = renderer.width();
    const float h = renderer.height();
    const float margin = 64.f;
    const float gap = 32.f;
    const float panel_h = std::min(760.f, h - 150.f);
    const float y = (h - panel_h) * 0.5f;
    const float panel_w = (w - margin * 2.f - gap) * 0.5f;
    const float padding = 32.f;
    const float left_x = margin;
    const float right_x = left_x + panel_w + gap;

    draw_panel(renderer, left_x, y, panel_w, panel_h);
    renderer.text("PROCESSOR", 28.f, kDim, left_x + padding, y + 46.f, Anchor::ML, true);

    const std::string model = cpu.modelo;
    renderer.text(model, 23.f, kText, left_x + padding, y + 94.f, Anchor::ML,
                  false, uiw::fit_scale(renderer, model, 23.f, false, panel_w - padding * 2.f));
    const std::string hypervisor = "Environment: " + std::string(cpu.hypervisor);
    renderer.text(hypervisor, 21.f, kDim, left_x + padding, y + 132.f, Anchor::ML,
                  false, uiw::fit_scale(renderer, hypervisor, 21.f, false, panel_w - padding * 2.f));

    const double cpu_usage = static_cast<double>(cpu.uso_total_percent);
    renderer.text(num(cpu_usage) + "%", 76.f, kText, left_x + padding, y + 220.f,
                  Anchor::ML, true);
    if (cpu.frequencia_mhz > 0) {
        const std::string frequency = inum(static_cast<long long>(cpu.frequencia_mhz)) + " MHz";
        renderer.text(frequency, 25.f, kDim, left_x + panel_w - padding, y + 228.f,
                      Anchor::MR, false,
                      uiw::fit_scale(renderer, frequency, 25.f, false, panel_w * 0.38f));
    }
    draw_bar(renderer, left_x + padding, y + 286.f, panel_w - padding * 2.f,
             16.f, static_cast<float>(cpu_usage), kAccent);

    const std::string temperature =
        static_cast<double>(cpu.temperatura_celsius) > 0
            ? "Temperature: " + num(static_cast<double>(cpu.temperatura_celsius)) + " °C"
            : "Temperature unavailable";
    renderer.text(temperature, 23.f, kDim, left_x + padding, y + 344.f,
                  Anchor::ML, false,
                  uiw::fit_scale(renderer, temperature, 23.f, false, panel_w - padding * 2.f));

    const int cores = std::min<int>(16, static_cast<int>(cpu.uso_por_nucleo.size()));
    const int columns = std::clamp(static_cast<int>((panel_w - padding * 2.f) / 145.f), 1, 4);
    const float cell_w = (panel_w - padding * 2.f) / columns;
    for (int i = 0; i < cores; ++i) {
        const float cx = left_x + padding + (i % columns) * cell_w;
        const float cy = y + 410.f + (i / columns) * 68.f;
        const std::string label = "Core " + inum(i) + " " +
            num(static_cast<double>(cpu.uso_por_nucleo[i]), 0) + "%";
        renderer.text(label, 19.f, kDim, cx, cy, Anchor::ML,
                      false, uiw::fit_scale(renderer, label, 19.f, false, cell_w - 16.f));
        draw_bar(renderer, cx, cy + 18.f, cell_w - 20.f, 9.f,
                 static_cast<float>(cpu.uso_por_nucleo[i]), Color{110, 190, 255, 255});
    }

    draw_panel(renderer, right_x, y, panel_w, panel_h);
    renderer.text("RAM MEMORY", 28.f, kDim, right_x + padding, y + 46.f, Anchor::ML, true);
    const double memory_usage = static_cast<double>(mem.uso_total_percent);
    renderer.text(num(memory_usage) + "%", 76.f, kText, right_x + padding, y + 160.f,
                  Anchor::ML, true);
    const std::string memory_amount =
        inum(static_cast<long long>(mem.usada_mb)) + " / " +
        inum(static_cast<long long>(mem.total_mb)) + " MB";
    renderer.text(memory_amount, 25.f, kDim, right_x + panel_w - padding, y + 170.f,
                  Anchor::MR, false,
                  uiw::fit_scale(renderer, memory_amount, 25.f, false, panel_w * 0.48f));
    draw_bar(renderer, right_x + padding, y + 232.f, panel_w - padding * 2.f,
             16.f, static_cast<float>(memory_usage), Color{190, 120, 255, 255});

    struct MemoryRow {
        const char* label;
        long long value;
    };
    const MemoryRow rows[] = {
        {"Available", static_cast<long long>(mem.disponivel_mb)},
        {"Cache", static_cast<long long>(mem.cache_mb)},
        {"Kernel (wired)", static_cast<long long>(mem.wired_mb)}
    };
    for (int i = 0; i < 3; ++i) {
        const float row_y = y + 330.f + i * 76.f;
        const std::string value = inum(rows[i].value) + " MB";
        renderer.text(rows[i].label, 23.f, kDim, right_x + padding, row_y,
                      Anchor::ML, false,
                      uiw::fit_scale(renderer, rows[i].label, 23.f, false, panel_w * 0.52f));
        renderer.text(value, 25.f, kText, right_x + panel_w - padding, row_y,
                      Anchor::MR, true,
                      uiw::fit_scale(renderer, value, 25.f, true, panel_w * 0.34f));
    }

    uiw::hint(renderer, "Backspace: menu");
}

void ShellScreens::settings(Renderer& renderer, const StateManager& state, bool blur_on) {
    const bool en = LanguageService::instance().get() == Language::English;
    const std::vector<ListItem> items = {
        {en ? "Performance HUD" : "HUD de desempenho", state.is_overlay_ativo() ? (en ? "ON" : "ATIVADO") : (en ? "OFF" : "DESATIVADO")},
        {en ? "Blur effect" : "Efeito de blur", blur_on ? (en ? "ON" : "ATIVADO") : (en ? "OFF" : "DESATIVADO")},
        {en ? "Switch profile" : "Trocar de perfil", ""},
        {en ? "Hardware / System" : "Hardware / Sistema", ""},
        {en ? "Language" : "Idioma", en ? "English" : "Português (Brasil)"},
        {en ? "Shut down" : "Desligar", ""}
    };
    const float panel_h = 76.f + 48.f + 78.f * static_cast<float>(items.size()) + 48.f;
    list(renderer, en ? "Settings" : "Configurações", items,
         (renderer.height() - panel_h) * 0.5f, 900.f);
    uiw::hint(renderer, en ? "Enter: select    Back: menu" : "Enter: alterar    Voltar: menu");
}

void ShellScreens::in_game(Renderer& renderer) {
    const float w = renderer.width();
    const float h = renderer.height();
    const float panel_w = std::min(900.f, w - 96.f);
    const float panel_h = std::min(360.f, h * 0.44f);
    const float x = (w - panel_w) * 0.5f;
    const float y = (h - panel_h) * 0.5f;

    draw_panel(renderer, x, y, panel_w, panel_h);
    std::string name = "Aplicativo";
    if (apps_ && home_sel_ >= 0 && home_sel_ < static_cast<int>(apps_->size())) {
        name = (*apps_)[home_sel_].name;
    }

    renderer.text("EM EXECUÇÃO", 27.f, kDim, w * 0.5f, y + panel_h * 0.22f,
                  Anchor::MC, true);
    renderer.text(name, 48.f, kText, w * 0.5f, y + panel_h * 0.47f,
                  Anchor::MC, true,
                  uiw::fit_scale(renderer, name, 48.f, true, panel_w - 80.f));
    renderer.text("O aplicativo foi iniciado.", 25.f, kDim,
                  w * 0.5f, y + panel_h * 0.69f, Anchor::MC);
    renderer.text("Feche o jogo para retornar", 23.f, kDim,
                  w * 0.5f, y + panel_h * 0.88f, Anchor::MC);
}

void ShellScreens::hud(Renderer& renderer, const CpuStatus& cpu, const MemoryStatus& mem) {
    const float w = renderer.width();
    const float margin = 48.f;

    std::string text = "CPU " + num(static_cast<double>(cpu.uso_total_percent)) + "%";
    if (static_cast<double>(cpu.temperatura_celsius) > 0) {
        text += "  " + num(static_cast<double>(cpu.temperatura_celsius), 0) + "°C";
    }
    text += "   RAM " + inum(static_cast<long long>(mem.usada_mb)) + "/" +
            inum(static_cast<long long>(mem.total_mb)) + " MB";

    const float text_scale = uiw::fit_scale(renderer, text, 26.f, false, w - margin * 2.f - 50.f);
    const float text_width = renderer.text_width(text, 26.f) * text_scale;
    const float panel_w = std::min(w - margin * 2.f, text_width + 52.f);
    const float panel_h = 62.f;
    const float x = w - margin - panel_w;
    const float y = 112.f;

    renderer.glass(x, y, panel_w, panel_h, 28.f,
                   Color{20, 26, 50, 165}, 1.f, true);
    renderer.text(text, 26.f, kText, x + panel_w * 0.5f,
                  y + panel_h * 0.5f, Anchor::MC, false, text_scale);
}

void ShellScreens::fade_in(Renderer& renderer, float alpha) {
    if (alpha >= 1.f) return;
    renderer.rect(0.f, 0.f, renderer.width(), renderer.height(),
                  fade(Color{0, 0, 0, 255}, 1.f - alpha));
}
