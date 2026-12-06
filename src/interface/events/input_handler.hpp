#pragma once
#include "core/state.hpp"
#include "interface/events/ui_events.hpp"
#include <string>
#include <utility>
namespace burpos::events {
class InputHandler {
public:
 explicit InputHandler(EventBus& bus):bus_(bus){}
 void set_focus(std::string id){focus_=std::move(id);}
 const std::string& focus()const{return focus_;}
 bool handle(InputAction action);
private: EventBus& bus_; std::string focus_;
};
}
