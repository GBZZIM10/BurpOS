#include "interface/rendering/effects/effects.hpp"
#include <algorithm>
namespace burpos::rendering::effects {
void draw_focus_ring(Renderer& r,float x,float y,float w,float h,float radius,float a){a=std::clamp(a,0.f,1.f);r.shadow(x,y,w,h,radius,18.f,{70,145,255,static_cast<unsigned char>(105*a)},2.f);r.rrect_outline(x,y,w,h,radius,2.f,{130,190,255,static_cast<unsigned char>(220*a)});}
void draw_vignette(Renderer& r,float w,float h,float s){s=std::clamp(s,0.f,1.f); const int bands=12; for(int i=0;i<bands;++i){float t=static_cast<float>(i+1)/bands; unsigned char a=static_cast<unsigned char>(s*18*t); float inset=(1-t)*std::min(w,h)*.12f; r.rrect_outline(inset,inset,w-2*inset,h-2*inset,24.f,18.f,{0,0,0,a});}}
}
