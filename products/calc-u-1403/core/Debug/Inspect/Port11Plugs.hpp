#pragma once
#include <array>
#include <string>

// What is plugged into the 11-pin port, as the INSPECTOR's views name it.

namespace c1403 {

struct Port11Plugs {
    bool printer = false;   // the CE-126P
    bool ce140f = false;    // the CE-140F
    bool hostDrive = false; // the host drive: X: alone, Y: beside the CE-140F
    std::string folder;     // the host drive's; empty: none chosen
    struct Disk {
        bool in = false;
        int side = 0;
    };
    std::array<Disk, 2> disks;   // the CE-140F's X: and Y:
};

} // namespace c1403
