#pragma once
// data_model.hpp - dados que o C++ entrega ao XML: variaveis e datasets.
// No XML: text="{titulo}" (campo da linha do item ou variavel global) e
// {@dataset.campo} (campo do item selecionado de um dataset).

#include <string>
#include <unordered_map>
#include <vector>

namespace burpos::layout {

using Fields = std::unordered_map<std::string, std::string>;

class DataModel {
public:
    void set_var(const std::string& key, std::string value) { vars_[key] = std::move(value); }
    void set_rows(const std::string& dataset, std::vector<Fields> rows) {
        sets_[dataset] = std::move(rows);
    }
    const std::vector<Fields>* rows(const std::string& dataset) const {
        auto it = sets_.find(dataset);
        return it == sets_.end() ? nullptr : &it->second;
    }
    std::string var(const std::string& key) const {
        auto it = vars_.find(key);
        return it == vars_.end() ? std::string{} : it->second;
    }
    size_t count(const std::string& dataset) const {
        const auto* r = rows(dataset);
        return r ? r->size() : 0;
    }

private:
    std::unordered_map<std::string, std::string> vars_;
    std::unordered_map<std::string, std::vector<Fields>> sets_;
};

// Estado de foco compartilhado entre FocusManager e LayoutEngine.
struct FocusView {
    struct Box { float x = 0, y = 0, w = 0, h = 0; };
    std::string focused;                                  // chave do grupo com foco
    std::unordered_map<std::string, int> index;           // item selecionado por grupo
    std::unordered_map<std::string, float> scroll;        // rolagem suavizada (em itens)
    std::unordered_map<std::string, int> visible;         // itens visiveis (preenchido ao desenhar)
    std::unordered_map<std::string, Box> boxes;           // area de cada grupo (ultimo frame)
    float time = 0.f;
};

}  // namespace burpos::layout
