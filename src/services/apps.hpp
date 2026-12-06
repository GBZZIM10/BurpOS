#pragma once
#include <string>
#include <utility>
#include <vector>
namespace burpos::services {
struct AppDescriptor { std::string id,name,description,category,executable,icon; bool installed=false; };
class AppRegistry {
public:
 bool add(AppDescriptor app) { if(app.id.empty()) return false; for(const auto& a:apps_) if(a.id==app.id) return false; apps_.push_back(std::move(app)); return true; }
 bool remove(const std::string& id) { for(auto i=apps_.begin();i!=apps_.end();++i) if(i->id==id){apps_.erase(i);return true;} return false; }
 const AppDescriptor* find(const std::string& id) const { for(const auto& a:apps_) if(a.id==id)return &a; return nullptr; }
 const std::vector<AppDescriptor>& all()const{return apps_;}
private: std::vector<AppDescriptor> apps_;
};
}
