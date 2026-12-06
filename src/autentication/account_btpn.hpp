#pragma once
#include <string>
namespace burpos::authentication {
// BTPN is an authentication provider adapter. It deliberately fails closed until credentials
// and a provider endpoint are configured; it never fabricates an authenticated session.
struct Result { bool authenticated=false; std::string account_id, error; };
Result authenticate(const std::string& username,const std::string& password);
}
