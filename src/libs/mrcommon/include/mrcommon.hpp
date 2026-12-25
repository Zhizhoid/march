#pragma once

#include <cinttypes>
#include <cstdint>

namespace mr {

enum class Status : uint8_t {
    OK = 0,
    ERROR = 1,
};

const char *status_to_str(Status status);

} // namespace mr

#define MR_FS_I32 "%" PRIi32
#define MR_FS_U32 "%" PRIu32
#define MR_FS_X32 "%" PRIx32
#define MR_FS_I64 "%" PRIi64
#define MR_FS_U64 "%" PRIu64
#define MR_FS_X64 "%" PRIx64
