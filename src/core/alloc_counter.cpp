// Counted global operator new: every heap allocation through new/new[] on a thread bumps that thread's counter.
// The sanitizer build keeps the runtime's operator new (it owns it there) and counts nothing.
#include <cstdlib>
#include <new>

#include "core/types.h"

namespace {
thread_local lw::u64 t_allocations = 0;  // trivial type: no TLS constructor, safe inside operator new
}  // namespace

lw::u64 lw::allocationCount() { return t_allocations; }

#ifndef LW_SANITIZE
namespace {
void* countedAlloc(std::size_t size) {
    ++t_allocations;
    return std::malloc(size ? size : 1);
}
}  // namespace

void* operator new(std::size_t size) {
    void* p = countedAlloc(size);
    if (!p) std::abort();
    return p;
}
void* operator new[](std::size_t size) {
    void* p = countedAlloc(size);
    if (!p) std::abort();
    return p;
}
void* operator new(std::size_t size, const std::nothrow_t&) noexcept { return countedAlloc(size); }
void* operator new[](std::size_t size, const std::nothrow_t&) noexcept { return countedAlloc(size); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
#endif
