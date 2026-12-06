#pragma once
#include "interface/renderer.hpp"
#include <string>
namespace burpos::components {
class Text { public: std::string value; float size=20.f; ui::Color color{240,244,255,255}; bool bold=false; ui::Anchor anchor=ui::Anchor::TL; void draw(Renderer&,float x,float y) const; };
}
