// Fuzzes wayfire's config-file loader (subprojects/wf-config/src/file.cpp): wayfire.ini text is
// parsed into a configuration built from the real plugin metadata (metadata/*.xml), so every
// option value goes through its typed parser (types.cpp, compound-option.cpp, duration.cpp),
// then the result is serialized back with save_configuration_options_to_string().
//
// The metadata directory is the repo's metadata/, located relative to the executable
// (<repo>/mayhem/out/<exe> -> <repo>/metadata), or WAYFIRE_FUZZ_METADATA when set.
// The metadata is parsed once into a template configuration that is never modified; every input
// gets a fresh manager holding deep clones of its sections (section_t::clone_with_name clones
// each option), so nothing an input sets survives into the next one.
#include <cstddef>
#include <cstdint>
#include <string>
#include <unistd.h>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <libxml/parser.h>
#include <wayfire/config/file.hpp>
#include "quiet_log.hpp"

static std::string metadata_dir;
static wf::config::config_manager_t *pristine;

extern "C" int LLVMFuzzerInitialize(int *argc, char ***argv) {
    fuzz::quiet_log();
    if (const char *env = getenv("WAYFIRE_FUZZ_METADATA")) {
        metadata_dir = env;
    } else {
        char buf[PATH_MAX];
        ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
        std::string exe = n > 0 ? std::string(buf, n) : std::string((*argv)[0]);
        metadata_dir = exe.substr(0, exe.rfind('/') + 1) + "../../metadata";
    }
    pristine = new wf::config::config_manager_t();
    wf::config::load_configuration_options_from_xml_dirs(*pristine, {metadata_dir});
    if (pristine->get_all_sections().empty()) {
        fprintf(stderr, "fuzz_config_ini: no plugin metadata found in %s\n", metadata_dir.c_str());
        abort();
    }
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    wf::config::config_manager_t cfg;
    for (auto& section : pristine->get_all_sections()) {
        cfg.merge_section(section->clone_with_name(section->get_name()));
    }
    std::string text(reinterpret_cast<const char *>(data), size);
    wf::config::load_configuration_options_from_string(cfg, text, "fuzz.ini");
    std::string out = wf::config::save_configuration_options_to_string(cfg);
    // Re-load the serialized form: the saver must produce text the loader accepts.
    wf::config::load_configuration_options_from_string(cfg, out, "fuzz-roundtrip.ini");
    return 0;
}
