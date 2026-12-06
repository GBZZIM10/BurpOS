#include "interface/components/card.hpp"
namespace burpos::components {
void Card::draw(Renderer& r,float x,float y,float w,float h,const CardStyle& s) const {
 r.shadow(x,y,w,h,s.radius,focused?24.f:12.f,{0,0,0,150},focused?7.f:3.f);
 r.rrect(x,y,w,h,s.radius,focused?ui::mix(s.surface,{55,100,165,255},.25f):s.surface);
 if(!image_path.empty()) r.image(r.load_image(image_path),x+5,y+5,w-10,h*.68f,s.radius-3,1.f,0.f,true);
 r.rrect_outline(x,y,w,h,s.radius,focused?2.f:1.f,focused?ui::Color{115,175,255,220}:s.outline);
 r.text(title,20,{245,248,255,255},x+16,y+h*.73f,ui::Anchor::TL,true);
 if(!subtitle.empty()) r.text(subtitle,14,{160,174,198,255},x+16,y+h*.86f,ui::Anchor::TL);
}
}
