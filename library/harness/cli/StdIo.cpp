// Standard input and output for `calcu` and an app's `--serve`.
#include "Cli.hpp"
#include <cstdio>
#include <iostream>
#include <string>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#endif

namespace calcu::harness::cli {

namespace {

#ifdef _WIN32
bool hasHandle(DWORD which) {
    const HANDLE h = GetStdHandle(which);
    return h != nullptr && h != INVALID_HANDLE_VALUE;
}

// A GUI-subsystem program (the Qt apps) gets the standard handles its
// starter hands over (a pipe from a test kit) and uses them as they are;
// started from a console without redirection it has none, so it takes the
// console of its parent.
void standardHandles() {
    if (hasHandle(STD_INPUT_HANDLE) || hasHandle(STD_OUTPUT_HANDLE)) return;
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) return;
    FILE* f = nullptr;
    (void)freopen_s(&f, "CONIN$", "r", stdin);
    (void)freopen_s(&f, "CONOUT$", "w", stdout);
    if (!hasHandle(STD_ERROR_HANDLE)) (void)freopen_s(&f, "CONOUT$", "w", stderr);
}
#endif

} // namespace

Io standardIo() {
#ifdef _WIN32
    standardHandles();
    // Text mode would write \n as \r\n; the reader drops \r.
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    std::ios::sync_with_stdio(false);
    Io io;
    io.readLine = []() -> std::optional<std::string> {
        std::string line;
        if (!std::getline(std::cin, line)) return std::nullopt;
        return line;
    };
    io.out = [](const std::string& s) {
        std::cout << s;
        std::cout.flush();   // one reply at a time over a pipe (serve)
    };
    io.err = [](const std::string& s) { std::cerr << s; };
    return io;
}

} // namespace calcu::harness::cli
