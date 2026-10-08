#pragma once

#include <cstdint>

enum class Status : uint8_t {
    OK = 0,
    ERROR = 1,
};

const char *status_to_str(Status status);
