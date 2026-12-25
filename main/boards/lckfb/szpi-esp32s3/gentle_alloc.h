#pragma once

#include <cstdlib>

#ifdef ESP_PLATFORM
#include <esp_heap_caps.h>
#endif

inline void* GentleAlloc(size_t bytes) {
#ifdef ESP_PLATFORM
    void* memory = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (memory) {
        return memory;
    }
#endif
    return std::malloc(bytes);
}

inline void GentleFree(void* memory) { std::free(memory); }
