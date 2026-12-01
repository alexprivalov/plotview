#pragma once

#include <cstdint>
#include <expected>
#include <span>

#include "plotview_bridge/ffi.h"

namespace pv {

// The C++ entry point for parsing: an owned job, or the error with its byte offset.
inline std::expected<rust::Box<Job>, ParseError> parse(std::span<const uint8_t> hpgl)
{
    ParseResult r = parse_result({ hpgl.data(), hpgl.size() });
    if (r.error.kind != ErrorKind::None) {
        return std::unexpected(std::move(r.error));
    }
    return std::move(r.job);
}

} // namespace pv
