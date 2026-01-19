#include <cassert>
#include <iostream>
#include <vector>
#include <algorithm>
#include <stdexcept>

#include "../include/SlabAllocator64.h"

using slab_allocator::slab_allocator64;

void test_request_slot_never_returns_null() {
    slab_allocator64 slab_allocator{};

    constexpr size_t N = 24;
    std::vector<void*> v;
    v.reserve(N);

    std::cout << "*** TEST 1: Request " << N << " slots; none should be nullptr\n";
    for (size_t i = 0; i < N; i++) {
        void* p = slab_allocator.request_slot();
        assert(p != nullptr);

        if (i % 5 == 0) {
            std::cout << "**  " << i << ": " << p << "\n";
        }
        v.push_back(p);
    }
    std::cout << "*** finished\n\n";
}

void test_every_slot_must_be_unique() {
    slab_allocator64 slab_allocator{};

    constexpr size_t N = 128;
    std::vector<void*> v;
    v.reserve(N);

    std::cout << "*** TEST 2: Every slot must be unique (no frees in between)\n";
    for (size_t i = 0; i < N; i++) {
        void* p = slab_allocator.request_slot();
        assert(std::find(v.begin(), v.end(), p) == v.end());
        v.push_back(p);
    }
    std::cout << "*** finished\n\n";
}

void test_lifo_reuse_after_free() {
    slab_allocator64 slab_allocator{};

    constexpr size_t N = 64;
    std::vector<void*> v;
    v.reserve(N);

    std::cout << "*** TEST 3: LIFO reuse after free\n";
    for (size_t i = 0; i < N; i++) {
        v.push_back(slab_allocator.request_slot());
        assert(v.back() != nullptr);
    }

    // Free in allocation order: free(v[0]), free(v[1]), ... free(v[N-1])
    for (size_t i = 0; i < N; i++) {
        slab_allocator.return_slot(v[i]);
    }

    // With a global LIFO free list, first request should return last freed slot.
    void* r0 = slab_allocator.request_slot();
    assert(r0 == v[N - 1]);

    void* r1 = slab_allocator.request_slot();
    assert(r1 == v[N - 2]);

    void* r2 = slab_allocator.request_slot();
    assert(r2 == v[N - 3]);

    std::cout << "*** finished\n\n";
}

void test_multi_page_allocation_still_unique() {
    slab_allocator64 slab_allocator{};

    // PAGE_SIZE=4096, SLOT_SIZE=64 => 64 slots/page minus header/alignment slack.
    // 400 should force multiple pages on any sane layout.
    constexpr size_t N = 400;
    std::vector<void*> v;
    v.reserve(N);

    std::cout << "*** TEST 4: Multi-page allocation (" << N << " slots) remains unique\n";
    for (size_t i = 0; i < N; i++) {
        void* p = slab_allocator.request_slot();
        assert(p != nullptr);
        v.push_back(p);
    }

    // uniqueness check (O(N^2) is fine for 400)
    for (size_t i = 0; i < N; i++) {
        for (size_t j = i + 1; j < N; j++) {
            assert(v[i] != v[j]);
        }
    }

    std::cout << "*** finished\n\n";
}

void test_invalid_free_middle_of_slot_throws() {
    slab_allocator64 slab_allocator{};

    std::cout << "*** TEST 5: Invalid free (middle of slot) throws\n";
    void* p = slab_allocator.request_slot();
    assert(p != nullptr);

    bool threw = false;
    try {
        slab_allocator.return_slot(static_cast<char*>(p) + 1);
    } catch (const std::invalid_argument&) {
        threw = true;
    }

    assert(threw && "Expected std::invalid_argument for return_slot(p+1)");
    std::cout << "*** finished\n\n";
}

// int main() {
//     test_request_slot_never_returns_null();
//     test_every_slot_must_be_unique();
//     test_lifo_reuse_after_free();
//     test_multi_page_allocation_still_unique();
//     test_invalid_free_middle_of_slot_throws();
//
//     std::cout << "ALL TESTS PASSED\n";
//     return 0;
// }
