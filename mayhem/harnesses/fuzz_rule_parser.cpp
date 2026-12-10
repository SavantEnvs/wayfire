// Fuzzes the wayfire window-rule language (subprojects/wf-utils: lexer, condition/action/rule
// parsers), as fed by the [window-rules] config section and wf::view_matcher_t. The parsed rule is
// printed and evaluated against a fixed fake view, which runs the condition tree; the lambda-rule
// parser (used by view matchers) gets the same text.
#include <cstddef>
#include <cstdint>
#include <exception>
#include <string>
#include <vector>
#include <wayfire/parser/rule_parser.hpp>
#include <wayfire/parser/lambda_rule_parser.hpp>
#include <wayfire/rule/rule.hpp>
#include <wayfire/rule/lambda_rule.hpp>
#include <wayfire/condition/access_interface.hpp>
#include <wayfire/action/action_interface.hpp>
#include <wayfire/lexer/lexer.hpp>

namespace {
// A fixed view: answers the identifiers window rules use with constant values.
struct fake_view : wf::access_interface_t {
    wf::variant_t get(const std::string& id, bool& error) override {
        error = false;
        if (id == "app_id") return std::string("firefox");
        if (id == "title") return std::string("Mozilla Firefox");
        if (id == "type") return std::string("toplevel");
        if (id == "focusable" || id == "floating" || id == "fullscreen") return true;
        if (id == "width") return 640;
        if (id == "alpha") return 0.5;
        error = true;
        return std::string("");
    }
};
struct fake_action : wf::action_interface_t {
    bool execute(const std::string&, const std::vector<wf::variant_t>&) override { return false; }
};
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    std::string text(reinterpret_cast<const char *>(data), size);
    fake_view view;
    fake_action act;
    try {
        wf::rule_parser_t p;
        auto rule = p.parse(text);
        if (rule) {
            (void)rule->to_string();
            rule->apply("created", view, act);
            rule->apply("maximized", view, act);
        }
    } catch (const std::exception&) {
        // syntax errors are reported by exceptions
    }
    try {
        wf::lambda_rule_parser_t lp;
        auto lr = lp.parse(text, [] () { return true; }, [] () { return false; });
        if (lr) {
            lr->apply("created", view);
        }
    } catch (const std::exception&) {
    }
    return 0;
}
