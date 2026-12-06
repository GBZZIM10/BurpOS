#pragma once
#include <algorithm>
#include <cmath>
namespace burpos::animation {
enum class Easing { Linear, EaseOutCubic, EaseInOutCubic };
class Animation {
public:
 void start(float from,float to,float duration,Easing easing=Easing::EaseOutCubic) { from_=from;to_=to;duration_=std::max(.0001f,duration);elapsed_=0; easing_=easing;running_=true;value_=from; }
 void update(float dt) { if(!running_) return; elapsed_=std::min(duration_,elapsed_+std::max(0.f,dt)); float t=elapsed_/duration_; if(easing_==Easing::EaseOutCubic)t=1-std::pow(1-t,3); else if(easing_==Easing::EaseInOutCubic)t=t<.5f?4*t*t*t:1-std::pow(-2*t+2,3)/2; value_=from_+(to_-from_)*t; if(elapsed_>=duration_)running_=false; }
 float value() const{return value_;} bool running()const{return running_;} void stop(){running_=false;}
private: float from_=0,to_=0,duration_=1,elapsed_=0,value_=0; Easing easing_=Easing::Linear; bool running_=false;
};
}
