#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>
namespace burpos::events {
enum class Type { Activate, Back, FocusNext, FocusPrevious, Direction, ValueChanged, PointerMove, PointerDown, PointerUp, Custom };
struct Event { Type type=Type::Custom; std::string target, name, value; float x=0.f,y=0.f; int direction=0; };
class EventBus {
public:
 using Handler=std::function<void(const Event&)>;
 std::uint64_t subscribe(Handler handler);
 void unsubscribe(std::uint64_t token);
 void publish(const Event& event) const;
private: std::uint64_t next_=1; std::unordered_map<std::uint64_t,Handler> handlers_;
};
}
