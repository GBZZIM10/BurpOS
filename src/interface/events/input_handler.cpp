#include "interface/events/input_handler.hpp"
namespace burpos::events {
bool InputHandler::handle(InputAction a){
 Event e; e.target=focus_;
 switch(a){
 case InputAction::CONFIRM:e.type=Type::Activate;break;
 case InputAction::BACK:e.type=Type::Back;break;
 case InputAction::UP:e.type=Type::Direction;e.direction=-1;break;
 case InputAction::DOWN:e.type=Type::Direction;e.direction=1;break;
 case InputAction::LEFT:e.type=Type::Direction;e.direction=-2;break;
 case InputAction::RIGHT:e.type=Type::Direction;e.direction=2;break;
 case InputAction::L1:e.type=Type::FocusPrevious;break;
 case InputAction::R1:e.type=Type::FocusNext;break;
 default:return false;
 }
 bus_.publish(e);return true;
}
}
