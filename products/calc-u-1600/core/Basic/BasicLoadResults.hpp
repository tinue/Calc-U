#pragma once
#include <cstdint>
#include <string>
#include <vector>

// The result of the fast tokenized BASIC loaders (PC1500BasicLoader /
// PC1600BasicLoader: a preset's BASIC `program:` and the GUI's Load
// Program… of BASIC).

/// loadBasicProgram() / loadBasicBinaryPayload()'s outcome. Addresses
/// are in the main CPU's address space (LH5801 on the PC-1500, SC7852 on the
/// PC-1600).
struct BasicLoadResult {
    bool ok = false;
    uint16_t baseAddr = 0;  // where the payload was written (the program start)
    uint16_t endAddr = 0;   // the 0xFF program-end marker
    std::string error;      // set when ok == false
    // For the app log: what failed while the load went on (warn), and the
    // loader's own detail (debug).
    std::vector<std::string> warnings, details;
};
