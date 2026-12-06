#include "services/language.hpp"
#include <cstdlib>
#include <filesystem>
#include <fstream>

LanguageService& LanguageService::instance() { static LanguageService s; return s; }
void LanguageService::set(Language l) { language_=l; save(); }
void LanguageService::load() {
    const char* home=std::getenv("HOME");
    std::string path=(std::getenv("BURPOS_DATA")?std::getenv("BURPOS_DATA"):std::string(home?home:".")+"/.burpos")+"/language.cfg";
    std::ifstream f(path);
    std::string v;
    if (f >> v) {
        if (v == "en" || v == "en-US") language_ = Language::English;
        else if (v == "pt" || v == "pt-BR") language_ = Language::PortugueseBR;
    }
}
void LanguageService::save() const {
    const char* home=std::getenv("HOME");
    std::string dir=std::getenv("BURPOS_DATA")?std::getenv("BURPOS_DATA"):std::string(home?home:".")+"/.burpos";
    std::filesystem::create_directories(dir);
    std::ofstream f(dir+"/language.cfg",std::ios::trunc); f<<(language_==Language::English?"en":"pt-BR")<<"\n";
}
std::string LanguageService::text(const std::string& k) const {
    static const std::unordered_map<std::string,std::string> pt={
      {"games","Games"},{"media","Media"},{"profiles","Quem está jogando?"},{"settings","Configurações"},
      {"system","Sistema"},{"freebsd","FreeBSD"},{"security","Segurança"},{"authentication","Autenticação"},
      {"update","Atualização"},{"checking","Verificando atualizações..."},{"none","Nenhuma atualização encontrada."},
      {"updating","Por favor, seu console está atualizando. Pode demorar um pouco; não desligue até terminar!"},
      {"complete","Atualização concluída com sucesso."},{"language","Idioma"},{"english","Inglês"},{"portuguese","Português"}
    };
    static const std::unordered_map<std::string,std::string> en={
      {"games","Games"},{"media","Media"},{"profiles","Who's playing?"},{"settings","Settings"},
      {"system","System"},{"freebsd","FreeBSD"},{"security","Security"},{"authentication","Authentication"},
      {"update","Update"},{"checking","Checking for updates..."},{"none","No updates found."},
      {"updating","Please wait while your console updates. This may take a while; do not turn it off!"},
      {"complete","Update completed successfully."},{"language","Language"},{"english","English"},{"portuguese","Portuguese"}
    };
    const auto& d=language_==Language::English?en:pt; auto i=d.find(k); return i==d.end()?k:i->second;
}