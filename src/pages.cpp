#include "pages.h"

#include <cstdint>
#include <new>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <sys/mman.h>
#include <unistd.h>
#endif

namespace irodori {
#if defined(_WIN32)
namespace {
constexpr size_t kHuge = size_t(2) << 20;
}  // namespace
#elif defined(MADV_HUGEPAGE)
namespace {

constexpr size_t kHuge = size_t(2) << 20;

size_t whole_pages(size_t bytes) {
    const size_t page = (size_t) sysconf(_SC_PAGESIZE);
    return (bytes + page - 1) / page * page;
}

}  // namespace
#endif

void * allocate_page_bytes(size_t bytes) {
#if defined(_WIN32)
    // VirtualAlloc, not operator new, for large buffers: VirtualFree returns
    // the whole reservation to the OS at once, which is what --low-memory
    // relies on between stages. No large pages (they need a privilege).
    if (bytes >= kHuge) {
        void * m = VirtualAlloc(nullptr, bytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        if (!m) throw std::bad_alloc();
        return m;
    }
#elif defined(MADV_HUGEPAGE)
    if (bytes >= kHuge) {
        const size_t size = whole_pages(bytes), mapped = size + kHuge;
        void * m = mmap(nullptr, mapped, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (m == MAP_FAILED) throw std::bad_alloc();
        const uintptr_t begin = (uintptr_t) m, aligned = (begin + kHuge - 1) & ~(uintptr_t) (kHuge - 1);
        if (aligned > begin) munmap(m, aligned - begin);
        if (begin + mapped > aligned + size) munmap((void *) (aligned + size), begin + mapped - aligned - size);
        madvise((void *) aligned, size, MADV_HUGEPAGE);
        return (void *) aligned;
    }
#endif
    return ::operator new(bytes);
}

void PagesFree::operator()(void * p) const {
    if (!p) return;
#if defined(_WIN32)
    if (bytes >= kHuge) {
        VirtualFree(p, 0, MEM_RELEASE);
        return;
    }
#elif defined(MADV_HUGEPAGE)
    if (bytes >= kHuge) {
        munmap(p, whole_pages(bytes));
        return;
    }
#endif
    ::operator delete(p);
}

}  // namespace irodori
