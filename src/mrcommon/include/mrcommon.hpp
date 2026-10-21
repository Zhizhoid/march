#pragma once

#include <cstdint>

namespace mr {

enum class Status : uint8_t {
    OK = 0,
    ERROR = 1,
};

const char *status_to_str(Status status);

} // namespace mr
