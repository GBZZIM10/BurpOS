#pragma once
#include "interface/renderer.hpp"
#include <string>
namespace burpos::components {
class Image { public: std::string source; bool cover=true; float opacity=1.f,dim=0.f,radius=0.f; void draw(Renderer&,float x,float y,float w,float h) const; };
}
