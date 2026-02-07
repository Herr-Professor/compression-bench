#include "utils/memory.h"

#if defined(__APPLE__)
#include <mach/mach.h>
#elif defined(__linux__)
#include <cstdio>
#include <sys/resource.h>
#endif

namespace compress::utils {

std::size_t peak_rss_bytes() {
#if defined(__APPLE__)
    mach_task_basic_info info;
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&info), &count) == KERN_SUCCESS) {
        return static_cast<std::size_t>(info.resident_size_max);
    }
    return 0;
#elif defined(__linux__)
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) == 0) {
        return static_cast<std::size_t>(usage.ru_maxrss) * 1024u;
    }
    return 0;
#else
    return 0;
#endif
}

std::size_t current_rss_bytes() {
#if defined(__APPLE__)
    mach_task_basic_info info;
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&info), &count) == KERN_SUCCESS) {
        return static_cast<std::size_t>(info.resident_size);
    }
    return 0;
#elif defined(__linux__)
    // Read from /proc/self/statm (field 1 = resident pages)
    std::size_t rss_pages = 0;
    FILE* f = fopen("/proc/self/statm", "r");
    if (f) {
        unsigned long dummy = 0;
        unsigned long rss = 0;
        if (fscanf(f, "%lu %lu", &dummy, &rss) == 2) {
            rss_pages = static_cast<std::size_t>(rss) * 4096u;
        }
        fclose(f);
    }
    return rss_pages;
#else
    return 0;
#endif
}

}  // namespace compress::utils
