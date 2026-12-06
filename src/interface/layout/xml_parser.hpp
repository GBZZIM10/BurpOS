#pragma once

#include "interface/layout/layout_node.hpp"

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace tinyxml2 {
class XMLDocument;
class XMLElement;
}  // namespace tinyxml2

namespace burpos::layout {

// Formato:
//   <interface>
//     <include src="components.xml"/>      (opcional; carrega <templates>)
//     <templates><template name="card">...</template></templates>
//     <screen ...> ... <use template="card" id="x" text="..."/> ... </screen>
//   </interface>
class XmlParser {
public:
    XmlParser();
    ~XmlParser();

    bool load_file(const std::string& path, Node& output);
    bool load_string(const std::string& xml, Node& output);

    const std::string& error() const { return error_; }
    // Arquivos lidos na ultima carga (principal + includes), para recarga automatica.
    const std::vector<std::string>& files() const { return files_; }

private:
    bool parse_root(const tinyxml2::XMLElement* root, const std::string& base_dir, Node& output);
    bool collect_templates(const tinyxml2::XMLElement* root, const std::string& base_dir, int depth);
    bool parse_element(const void* element, Node& output, int depth);

    std::string error_;
    std::vector<std::string> files_;
    std::vector<std::unique_ptr<tinyxml2::XMLDocument>> docs_;
    std::unique_ptr<tinyxml2::XMLDocument> scratch_;
    std::unordered_map<std::string, const tinyxml2::XMLElement*> templates_;
};

}  // namespace burpos::layout
