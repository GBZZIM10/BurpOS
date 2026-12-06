#include "interface/events/ui_events.hpp"
#include <utility>
namespace burpos::events {
std::uint64_t EventBus::subscribe(Handler h){if(!h)return 0;const auto id=next_++;handlers_.emplace(id,std::move(h));return id;}
void EventBus::unsubscribe(std::uint64_t id){handlers_.erase(id);}
void EventBus::publish(const Event& e)const{std::vector<Handler> copy;copy.reserve(handlers_.size());for(const auto& pair:handlers_)copy.push_back(pair.second);for(const auto& h:copy)if(h)h(e);}
}
