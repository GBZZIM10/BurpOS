#include "autentication/account_btpn.hpp"
namespace burpos::authentication {
Result authenticate(const std::string& username,const std::string& password) {
 if(username.empty()||password.empty()) return {false,{},"Usuário e senha são obrigatórios."};
 return {false,{},"Provedor BTPN não configurado. Nenhuma sessão foi criada."};
}
}
