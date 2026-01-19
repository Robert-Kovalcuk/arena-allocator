#include "../include/allocator/slab/SlabAllocator.h"

#include <cassert>
#include <cstdint>
#include <unordered_set>
#include <vector>

using slab_allocator::SlabAllocator;

namespace {

struct alignas(32) A32 {
    std::uint64_t x = 0;
};

struct Lifetime {
    static inline int live = 0;
    int v = 0;
    Lifetime() { ++live; }
    explicit Lifetime(int x) : v(x) { ++live; }
    ~Lifetime() { --live; }
};

} // namespace

int main() {
    // 1) Alignment
    {
        SlabAllocator<A32> a;
        std::vector<A32*> ptrs;
        ptrs.reserve(128);

        for (int i = 0; i < 128; ++i) {
            auto* p = a.make();
            assert(p != nullptr);
            assert(reinterpret_cast<std::uintptr_t>(p) % 32 == 0);
            ptrs.push_back(p);
        }
        for (auto* p : ptrs) a.destroy(p);
    }

    // 2) Lifetime (ctor/dtor counters)
    {
        SlabAllocator<Lifetime> a;
        assert(Lifetime::live == 0);

        std::vector<Lifetime*> ptrs;
        ptrs.reserve(100);

        for (int i = 0; i < 100; ++i) ptrs.push_back(a.make(i));
        assert(Lifetime::live == 100);

        for (auto* p : ptrs) a.destroy(p);
        assert(Lifetime::live == 0);
    }

    // 3) Reuse (LIFO expected)
    {
        SlabAllocator<Lifetime> a;
        std::vector<Lifetime*> first;
        first.reserve(64);

        for (int i = 0; i < 64; ++i) first.push_back(a.make(i));
        for (auto* p : first) a.destroy(p);

        std::vector<Lifetime*> second;
        second.reserve(64);
        for (int i = 0; i < 64; ++i) second.push_back(a.make(i));

        // If we destroyed in allocation order and reclaim list is LIFO,
        // the next allocations should come back in reverse order.
        for (int i = 0; i < 64; ++i) {
            assert(second[i] == first[63 - i]);
        }

        for (auto* p : second) a.destroy(p);
    }

    // 4) Invalid free ignored (misaligned pointer does not corrupt reuse)
    {
        SlabAllocator<Lifetime> a;

        auto* p = a.make(123);
        auto* bad = reinterpret_cast<Lifetime*>(reinterpret_cast<char*>(p) + 1);

        a.destroy(bad);      // should do nothing
        a.destroy(p);        // valid reclaim

        auto* q = a.make(456);
        assert(q == p);      // proves free list wasn’t corrupted by invalid destroy
        a.destroy(q);
    }

    // 5) Multi-page uniqueness
    {
        struct Small { std::uint64_t x = 0; };

        SlabAllocator<Small> a;

        constexpr int N = 2000; // should exceed one 4K page for typical slot sizing
        std::unordered_set<std::uintptr_t> seen;
        seen.reserve(N * 2);

        std::vector<Small*> ptrs;
        ptrs.reserve(N);

        for (int i = 0; i < N; ++i) {
            auto* p = a.make();
            assert(p != nullptr);

            const auto addr = reinterpret_cast<std::uintptr_t>(p);
            const auto [it, inserted] = seen.insert(addr);
            assert(inserted); // uniqueness
            ptrs.push_back(p);
        }

        for (auto* p : ptrs) a.destroy(p);
    }

    // invalid free: outside page range
    {
        SlabAllocator<Lifetime> a;
        auto* p = a.make(1);

        // Far away pointer: should be rejected by find_owning_page.
        auto* far = reinterpret_cast<Lifetime*>(
            reinterpret_cast<std::uintptr_t>(p) + 1'000'000u);

        a.destroy(far);
        a.destroy(p);

        auto* q = a.make(2);
        assert(q == p);
        a.destroy(q);
    }

    // invalid free spam: multiple bad pointers should not corrupt freelist
    {
        SlabAllocator<Lifetime> a;
        auto* p = a.make(1);

        for (int k = 1; k <= 31; ++k) {
            auto* bad = reinterpret_cast<Lifetime*>(
                reinterpret_cast<char*>(p) + k);
            a.destroy(bad);
        }

        a.destroy(p);
        auto* q = a.make(2);
        assert(q == p);
        a.destroy(q);
    }

    // deterministic multi-page uniqueness
    {
        struct Small { std::uint64_t x = 0; };

        constexpr std::size_t page = 4096;
        constexpr std::size_t align = std::max(alignof(Small), alignof(void*));
        static_assert((align & (align - 1)) == 0);

        auto round_up = [](std::size_t sz, std::size_t a) constexpr {
            std::size_t mask = a - 1;
            return (sz + mask) & ~mask;
        };

        constexpr std::size_t slot = round_up(std::max(sizeof(Small), sizeof(void*)), align);
        static_assert(slot > 0);

        // Conservative: assume at least 64 bytes overhead. This guarantees spill on typical layouts.
        constexpr std::size_t slots_per_page = (page - 64) / slot;
        constexpr int N = static_cast<int>(2 * slots_per_page + 16);

        SlabAllocator<Small> a;

        std::unordered_set<std::uintptr_t> seen;
        seen.reserve(N * 2);
        std::vector<Small*> ptrs;
        ptrs.reserve(N);

        for (int i = 0; i < N; ++i) {
            auto* p = a.make();
            auto addr = reinterpret_cast<std::uintptr_t>(p);
            assert(seen.insert(addr).second);
            ptrs.push_back(p);
        }

        for (auto* p : ptrs) a.destroy(p);
    }

    {
        struct Small { std::uint64_t x = 0; };

        SlabAllocator<Small> a;

        constexpr int N = 4000;
        std::vector<Small*> ptrs;
        ptrs.reserve(N);

        for (int i = 0; i < N; ++i) ptrs.push_back(a.make());

        // Free every other one to create fragmentation pattern
        for (int i = 0; i < N; i += 2) a.destroy(ptrs[i]);

        // Reallocate N/2; should be unique and should come from reclaimed list
        std::unordered_set<std::uintptr_t> seen;
        seen.reserve(N);

        for (int i = 0; i < N/2; ++i) {
            auto* p = a.make();
            auto addr = reinterpret_cast<std::uintptr_t>(p);
            assert(seen.insert(addr).second);
        }

        // cleanup remaining original allocations
        for (int i = 1; i < N; i += 2) a.destroy(ptrs[i]);
    }

    {
        struct alignas(64) A64 { std::uint64_t x; };

        SlabAllocator<A64> a;
        for (int i = 0; i < 256; ++i) {
            auto* p = a.make();
            assert(reinterpret_cast<std::uintptr_t>(p) % 64 == 0);
            a.destroy(p);
        }
    }

    return 0;
}
