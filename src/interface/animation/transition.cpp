#include "interface/animation/transition.hpp"
namespace burpos::animation {
void Transition::begin(float d,bool entering){ if(entering){opacity_.start(0,1,d);offset_.start(22,0,d);}else{opacity_.start(1,0,d);offset_.start(0,-14,d);} }
void Transition::update(float dt){opacity_.update(dt);offset_.update(dt);}
}
