#pragma once
#include <string>
#include <utility>
#include <vector>
namespace burpos::account {
struct AccountSummary { std::string id,display_name,avatar_path; bool active=false; };
class AccountDirectory {
public:
 bool add(AccountSummary a){if(a.id.empty())return false;for(const auto& v:items_)if(v.id==a.id)return false;items_.push_back(std::move(a));return true;}
 bool activate(const std::string& id){bool found=false;for(auto& a:items_){a.active=(a.id==id);found|=a.active;}return found;}
 const std::vector<AccountSummary>& all()const{return items_;}
 const AccountSummary* active()const{for(const auto& a:items_)if(a.active)return &a;return nullptr;}
private: std::vector<AccountSummary> items_;
};
}
