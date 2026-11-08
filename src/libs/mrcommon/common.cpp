#include <mrcommon.hpp>

namespace mr {

const char *status_to_str(Status status) {
    switch (status) {
    case Status::OK:
        return "OK";
    case Status::ERROR:
        return "ERROR";
    default:
        /* TODO: have something like asserts or THIS_SHOULD_NEVER_HAPPENf */
        return "INVALID STATUS";
    }
}

} // namespace mr
