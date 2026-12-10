// Fuzzes wf-json (subprojects/wf-json/src/json.cpp), the yyjson wrapper every wayfire IPC
// message goes through: parse_string, then walk the tree with the typed accessors the IPC
// plugins use, copy it, mutate the copy and serialize both.
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <wayfire/nonstd/json.hpp>

static void walk(const wf::json_reference_t& v, int depth) {
    if (depth > 64) return;
    if (v.is_object()) {
        for (const auto& name : v.get_member_names()) {
            if (v.has_member(name)) walk(v[name], depth + 1);
        }
    } else if (v.is_array()) {
        for (size_t i = 0; i < v.size(); i++) walk(v[i], depth + 1);
    } else if (v.is_string()) {
        (void)v.as_string();
    } else if (v.is_int()) {
        (void)v.as_int();
    } else if (v.is_int64()) {
        (void)v.as_int64();
    } else if (v.is_uint()) {
        (void)v.as_uint();
    } else if (v.is_uint64()) {
        (void)v.as_uint64();
    } else if (v.is_double()) {
        (void)v.as_double();
    } else if (v.is_bool()) {
        (void)v.as_bool();
    }
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    std::string_view src(reinterpret_cast<const char *>(data), size);
    wf::json_t j;
    if (wf::json_t::parse_string(src, j).has_value()) {
        return 0; // parse error
    }
    walk(j, 0);
    std::string s = j.serialize();
    wf::json_t copy = j;
    if (copy.is_object()) {
        // what the IPC dispatcher reads from every request
        if (copy.has_member("method") && copy["method"].is_string()) (void)copy["method"].as_string();
        copy["fuzz"] = 1;
    } else if (copy.is_array()) {
        copy.append("fuzz");
    }
    (void)copy.serialize();
    wf::json_t again;
    (void)wf::json_t::parse_string(s, again);
    return 0;
}
