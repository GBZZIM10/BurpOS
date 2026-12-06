#pragma once
#include "interface/animation/animation.hpp"
namespace burpos::animation {
class Transition { public: void begin(float duration,bool entering=true); void update(float dt); float opacity()const{return opacity_.value();} float offset()const{return offset_.value();} bool finished()const{return !opacity_.running()&&!offset_.running();} private: Animation opacity_,offset_; };
}
