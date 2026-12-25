// core/common/errors.hpp — error codes for the firmware, as one std::error_category
#pragma once
#include <string>
#include <system_error>
#include <type_traits>

// Internal code returns std::expected<T, std::error_code>. message() builds a std::string, so it is
// for logs and tests only, never the control loop.

namespace balancer {

enum class Errc {
    Success = 0,
    InvalidArgument,
    InvalidState,
    UnknownParam,
    OutOfRange,
    DecodeFailed,
    BufferTooSmall,
    Unsupported,
    Io,
};

class ErrorCategory final : public std::error_category {
  public:
    const char *name() const noexcept override { return "balancer"; }

    std::string message(int value) const override {
        switch (static_cast<Errc>(value)) {
        case Errc::Success:
            return "success";
        case Errc::InvalidArgument:
            return "invalid argument";
        case Errc::InvalidState:
            return "not allowed in this state";
        case Errc::UnknownParam:
            return "unknown parameter";
        case Errc::OutOfRange:
            return "value out of range";
        case Errc::DecodeFailed:
            return "decode failed";
        case Errc::BufferTooSmall:
            return "buffer too small";
        case Errc::Unsupported:
            return "not supported";
        case Errc::Io:
            return "I/O error";
        }
        return "unknown error " + std::to_string(value);
    }
};

inline const std::error_category &error_category() noexcept {
    static const ErrorCategory category;
    return category;
}

// Found by argument-dependent lookup when an Errc converts to std::error_code.
inline std::error_code make_error_code(Errc errc) noexcept {
    return {static_cast<int>(errc), error_category()};
}

} // namespace balancer

template <>
struct std::is_error_code_enum<balancer::Errc> : std::true_type {};
