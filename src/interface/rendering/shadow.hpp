#pragma once
#include "interface/renderer.hpp"
namespace burpos::rendering { void draw_shadow(Renderer&,float x,float y,float w,float h,float radius,float softness,ui::Color color,float offset_y=0.f); }
