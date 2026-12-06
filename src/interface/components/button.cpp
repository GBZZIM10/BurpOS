#include "interface/components/button.hpp"
namespace burpos::components {
void Button::draw(Renderer& r,float x,float y,float w,float h,const ButtonStyle& s) const {
    auto bg=s.background; if(!enabled_) bg=ui::fade(bg,.42f); else if(focused_) bg=ui::mix(bg,{72,126,210,255},.42f);
    if(focused_) r.shadow(x,y,w,h,s.radius,16.f,{55,135,255,110},3.f);
    r.rrect(x,y,w,h,s.radius,bg);
    if(s.border_width>0) r.rrect_outline(x,y,w,h,s.radius,s.border_width,focused_?ui::Color{120,180,255,210}:s.border);
    r.text(label_,s.text_size,enabled_?s.foreground:ui::fade(s.foreground,.5f),x+w*.5f,y+h*.5f,ui::Anchor::MC,true);
}
}
