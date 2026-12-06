#include "interface/components/text.hpp"
namespace burpos::components { void Text::draw(Renderer& r,float x,float y) const { r.text(value,size,color,x,y,anchor,bold); } }
