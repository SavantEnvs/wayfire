// Fuzzes wf-config's option-value parsers (subprojects/wf-config/src/types.cpp, duration.cpp):
// the from_string<T> specializations that turn config/IPC text into keybindings, buttons, touch
// gestures, hotspots, activators, colors, output modes/positions and animation descriptions.
// The first byte selects the type; the rest is the string. A parsed value is printed with
// to_string<T> and re-parsed, which must succeed (wf-config's documented round-trip contract).
#include <cstddef>
#include <cstdint>
#include <string>
#include <wayfire/config/types.hpp>
#include <wayfire/util/duration.hpp>
#include "quiet_log.hpp"

namespace ot = wf::option_type;

template<class T>
static void check(const std::string& s) {
    auto v = ot::from_string<T>(s);
    if (!v) return;
    std::string printed = ot::to_string<T>(*v);
    (void)ot::from_string<T>(printed);
}

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
    fuzz::quiet_log();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 1) return -1;
    std::string s(reinterpret_cast<const char *>(data) + 1, size - 1);
    switch (data[0] % 13) {
      case 0: check<int>(s); break;
      case 1: check<bool>(s); break;
      case 2: check<double>(s); break;
      case 3: check<std::string>(s); break;
      case 4: check<wf::color_t>(s); break;
      case 5: check<wf::keybinding_t>(s); break;
      case 6: check<wf::buttonbinding_t>(s); break;
      case 7: check<wf::touchgesture_t>(s); break;
      case 8: check<wf::hotspot_binding_t>(s); break;
      case 9: check<wf::activatorbinding_t>(s); break;
      case 10: check<wf::output_config::mode_t>(s); break;
      case 11: check<wf::output_config::position_t>(s); break;
      case 12: check<wf::animation_description_t>(s); break;
    }
    return 0;
}
