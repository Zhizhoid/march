#include "logs.hpp"

#ifdef _WIN32
#include "windows.h"
#endif

namespace mr::logs {

#ifdef _WIN32
void init_windows() {
    SetConsoleOutputCP(CP_UTF8);
}
#endif

} // namespace mr::logs
