#include "formats/TextFormat.hpp"

#include <cstdarg>
#include <cstdio>

namespace calcu::formats {

std::string fmt(const char* format, ...) {
    char buf[512];
    va_list args;
    va_start(args, format);
    std::vsnprintf(buf, sizeof(buf), format, args);
    va_end(args);
    return buf;
}

std::string sizeLabel(std::uint32_t bytes) {
    return bytes != 0 && bytes % 1024 == 0 ? fmt("%uK", bytes / 1024) : fmt("%u B", bytes);
}

} // namespace calcu::formats
