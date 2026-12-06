#include "interface/components/image.hpp"
namespace burpos::components {
void Image::draw(Renderer& r,float x,float y,float w,float h) const { if(!source.empty()) r.image(r.load_image(source),x,y,w,h,radius,opacity,dim,cover); }
}
