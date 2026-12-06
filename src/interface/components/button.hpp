#pragma once
#include "interface/renderer.hpp"
#include <string>
#include <utility>
namespace burpos::components {
struct ButtonStyle { ui::Color background{38,52,76,255}, foreground{245,248,255,255}, border{255,255,255,45}; float radius=14.f, border_width=1.f, text_size=20.f; };
class Button {
public:
    void set_label(std::string v) { label_=std::move(v); }
    void set_enabled(bool v) { enabled_=v; }
    void set_focused(bool v) { focused_=v; }
    bool enabled() const { return enabled_; }
    bool activate() const { return enabled_; }
    void draw(Renderer&, float x,float y,float w,float h,const ButtonStyle& style={}) const;
private: std::string label_; bool enabled_=true, focused_=false;
};
}
