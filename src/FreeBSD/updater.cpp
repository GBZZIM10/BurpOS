#include "FreeBSD/updater.hpp"
#include <cctype>
namespace freebsd::updater {
Result check(){return {false,"A verificação de atualizações do sistema deve ser executada pelo gerenciador pkg do FreeBSD."};}
Result install(const std::string& name){
 if(name.empty()) return {false,"Nome de pacote vazio."};
 for(unsigned char c:name) if(!(std::isalnum(c)||c=='-'||c=='_'||c=='.')) return {false,"Nome de pacote inválido."};
 return {false,"Instalação automática não habilitada: execute pkg install com privilégios administrativos."};
}
}
