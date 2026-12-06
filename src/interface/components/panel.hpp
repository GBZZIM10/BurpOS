#pragma once
#include "interface/renderer.hpp"
namespace burpos::components {
struct PanelStyle { ui::Color fill{20,27,42,220}, outline{255,255,255,35}, shadow{0,0,0,100}; float radius=18.f, blur=0.f; };
class Panel { public: void draw(Renderer&,float x,float y,float w,float h,const PanelStyle& style = {}) const; };
}
