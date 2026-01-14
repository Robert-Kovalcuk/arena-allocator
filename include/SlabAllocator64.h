
#ifndef ALLOCATOR_SLABALLOCATOR64_H
#define ALLOCATOR_SLABALLOCATOR64_H

#include <cstdint>
#include <cstring>
#include <new>
#include <stdexcept>
#include <cstdlib>


constexpr size_t PAGE_SIZE = 4096;
constexpr size_t SLOT_SIZE = 64;

constexpr auto POINTER_IS_NOT_SLOT = "Pointer is not pointing to a slot";
constexpr auto POINTER_IS_NOT_PAGE = "Pointer is not pointing to a page";

static_assert(SLOT_SIZE % alignof(void*) == 0, "Slot size must preserve void* alignment");

namespace slab_allocator {
    struct Page {
        Page* m_next_page = nullptr;
        void* m_free_bump = nullptr;
    };

    struct slab_allocator64 {
        slab_allocator64();
        ~slab_allocator64();

        slab_allocator64(const slab_allocator64&) = delete;
        slab_allocator64& operator=(const slab_allocator64&) = delete;

        void* request_slot();
        void return_slot(void* slot);

    private:
        Page* m_page_head = nullptr;
        Page* m_current_page = nullptr;
        void* m_deallocated_slots_head = nullptr;

        [[nodiscard]] void* pop_deallocated_slot();
        [[nodiscard]] void* get_free_bumper_slot();
        [[nodiscard]] static Page* find_owning_page(const void* slot, Page* p);
        [[nodiscard]] void* allocate_page();
        [[nodiscard]] static void* get_aligned_slot_base(const Page* page);
        [[nodiscard]] static bool can_have_next_slot(const Page* page);

        static void free_page(Page* page);
        void free_all() const;
    };
}



#endif //ALLOCATOR_SLABALLOCATOR64_H