#pragma once
#include "interface/renderer.hpp"
#include <string>
namespace burpos::components {
struct CardStyle { ui::Color surface{24,31,46,235}; ui::Color outline{255,255,255,28}; float radius=18.f; };
class Card { public: std::string title,subtitle,image_path; bool focused=false; void draw(Renderer&,float x,float y,float w,float h,const CardStyle& style = {}) const; };
}
