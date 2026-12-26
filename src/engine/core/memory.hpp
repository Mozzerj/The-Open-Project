// Session diagnostics sample owned payloads without walking the heap.
// Buffer owners report actual capacity, separate from useful bytes and process RSS.
#pragma once
#include <cstddef>
#include <vector>

namespace top {
struct BufferUsage {
    std::size_t live{},reserved{},peak{},growths{};
    void observe(std::size_t bytes,std::size_t capacity) {
        live=bytes;
        growths+=capacity>reserved;
        reserved=capacity;
        if(peak<reserved) peak=reserved;
    }
};
}

namespace top {
// Never release a buffer while a caller owns a span. Trim only at reuse
// after a sustained lull, and ignore scratch contents in simulation equality.
template<class T> struct Scratch {
    std::vector<T> values;
    unsigned quiet{};
    std::vector<T>& beginUse() {
        bool oversized=values.capacity()>65536/sizeof(T) && values.size()<values.capacity()/8;
        quiet=oversized ? quiet+1 : 0;
        if(quiet==300) std::vector<T>().swap(values);
        values.clear();
        return values;
    }
    bool operator==(const Scratch&) const {return true;}
};
}
