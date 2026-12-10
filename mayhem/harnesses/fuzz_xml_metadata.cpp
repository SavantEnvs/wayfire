// Fuzzes wf-config's plugin-metadata XML reader (subprojects/wf-config/src/xml.cpp): every
// <plugin>/<object> element of the document becomes a section via create_section_from_xml_node,
// which parses option types, defaults, min/max, dynamic-list and compound-option entries
// (types.cpp, compound-option.cpp). Each option is then printed, cloned and reset.
#include <cstddef>
#include <cstdint>
#include <libxml/parser.h>
#include <libxml/tree.h>
#include <wayfire/config/xml.hpp>
#include <wayfire/config/section.hpp>
#include "quiet_log.hpp"

static void silent_xml_error(void *, const char *, ...) {}

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
    fuzz::quiet_log();
    xmlInitParser();
    xmlSetGenericErrorFunc(nullptr, silent_xml_error);
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    xmlDocPtr doc = xmlReadMemory(reinterpret_cast<const char *>(data), (int)size, "fuzz.xml",
        nullptr, XML_PARSE_NONET | XML_PARSE_NOERROR | XML_PARSE_NOWARNING);
    if (!doc) return 0;
    xmlNodePtr root = xmlDocGetRootElement(doc);
    if (root) {
        // wayfire's loader passes the children of the <wayfire> root element.
        for (xmlNodePtr node = root->children; node; node = node->next) {
            auto section = wf::config::xml::create_section_from_xml_node(node);
            if (!section) continue;
            (void)section->get_name();
            for (auto& opt : section->get_registered_options()) {
                std::string v = opt->get_value_str();
                (void)opt->get_default_value_str();
                auto clone = opt->clone_option();
                clone->set_value_str(v);
                clone->reset_to_default();
                (void)wf::config::xml::get_option_xml_node(opt);
            }
            (void)section->clone_with_name("fuzz-clone");
        }
    }
    xmlFreeDoc(doc);
    return 0;
}
