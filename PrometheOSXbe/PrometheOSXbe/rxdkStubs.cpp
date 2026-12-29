// Replaces libc++ operator new/delete to keep the demangler out of the XBE.
#include <stdlib.h>
#include <new>
void* operator new(size_t n) { void* p = malloc(n ? n : 1); if (!p) for (;;) { } return p; }
void* operator new[](size_t n) { void* p = malloc(n ? n : 1); if (!p) for (;;) { } return p; }
void* operator new(size_t n, const std::nothrow_t&) noexcept { return malloc(n ? n : 1); }
void* operator new[](size_t n, const std::nothrow_t&) noexcept { return malloc(n ? n : 1); }
void operator delete(void* p) noexcept { free(p); }
void operator delete[](void* p) noexcept { free(p); }
void operator delete(void* p, size_t) noexcept { free(p); }
void operator delete[](void* p, size_t) noexcept { free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { free(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { free(p); }
