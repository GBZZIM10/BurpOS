#include "interface/components/panel.hpp"
namespace burpos::components {
void Panel::draw(Renderer& r,float x,float y,float w,float h,const PanelStyle& s) const { if(s.blur>0) r.glass(x,y,w,h,s.radius,s.fill,1.f,true); else { r.shadow(x,y,w,h,s.radius,18.f,s.shadow,5.f); r.rrect(x,y,w,h,s.radius,s.fill); r.rrect_outline(x,y,w,h,s.radius,1.f,s.outline); } }
}
