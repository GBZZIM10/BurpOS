#pragma once
#include "interface/renderer.hpp"
namespace burpos::rendering::effects {
void draw_focus_ring(Renderer&,float x,float y,float w,float h,float radius,float intensity=1.f);
void draw_vignette(Renderer&,float width,float height,float strength=.22f);
}
