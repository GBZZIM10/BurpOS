#include "interface/rendering/shadow.hpp"
namespace burpos::rendering { void draw_shadow(Renderer& r,float x,float y,float w,float h,float radius,float softness,ui::Color c,float oy){r.shadow(x,y,w,h,radius,softness,c,oy);} }
