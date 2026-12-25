#ifdef _WIN32

#include "logs.hpp"

#include "windows.h"

namespace mr::logs {

void init_windows() {
    SetConsoleOutputCP(CP_UTF8);
}

} // namespace mr::logs

#endif
