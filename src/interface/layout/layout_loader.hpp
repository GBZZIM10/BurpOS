#pragma once

#include "interface/layout/layout_node.hpp"
#include "interface/layout/xml_parser.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace burpos::layout {

class LayoutLoader {
public:
    bool load(const std::string& path);

    // Recarrega se algum arquivo do layout (ou include) mudou em disco.
    // Devolve true quando recarregou com sucesso.
    bool reload_if_changed();

    const Node& root() const { return root_; }
    const std::string& error() const { return parser_.error(); }
    const std::string& path() const { return path_; }

private:
    void snapshot();

    struct Watched {
        std::string path;
        std::filesystem::file_time_type stamp{};
    };

    XmlParser parser_;
    Node root_;
    std::string path_;
    std::vector<Watched> watched_;
};

}  // namespace burpos::layout
