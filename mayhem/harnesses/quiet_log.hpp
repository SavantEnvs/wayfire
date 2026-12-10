// Shared by the wayfire fuzz harnesses: route wf-config's logger to a discarding stream at ERROR
// level so the fuzzer's output stays readable. The log level is set once and never changed by
// any input, so it is not state carried between inputs.
#pragma once
#include <ostream>
#include <streambuf>
#include <wayfire/util/log.hpp>

namespace fuzz {
struct null_buf : std::streambuf {
    int overflow(int c) override { return c; }
};
inline void quiet_log() {
    static null_buf buf;
    static std::ostream os(&buf);
    wf::log::initialize_logging(os, wf::log::LOG_LEVEL_ERROR, wf::log::LOG_COLOR_MODE_OFF);
}
}
