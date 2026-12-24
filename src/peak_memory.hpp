// probe.cpp and windows.cpp use this file to measure peak process residency.
// It uses operating system counters for platform-specific memory accounting.
#pragma once

#include <cstdint>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#elif defined(__linux__)
#include <fstream>
#include <string>
#endif

namespace top {
// Process high-water mark, including both worlds and runtime overhead.
inline std::uint64_t peak_resident_bytes() {
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS counters{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof counters))
        return counters.PeakWorkingSetSize;
#elif defined(__linux__)
    // getrusage can retain a launcher's pre-exec peak on Linux.
    std::ifstream status("/proc/self/status");
    std::string field;
    while (status >> field) {
        if (field == "VmHWM:") {
            std::uint64_t kib = 0;
            std::string unit;
            if (status >> kib >> unit && unit == "kB")
                return kib * 1024;
            break;
        }
        std::getline(status, field);
    }
#endif
    return 0;
}
} // namespace top
