//
// Created by bobok on 14/01/2026.
//

#include "../include/SlabAllocator64.h"

using slab_allocator::slab_allocator64;
using slab_allocator::Page;

slab_allocator64::slab_allocator64() {
    m_page_head = static_cast<Page *>(allocate_page());
    m_current_page = m_page_head;
}

slab_allocator64::~slab_allocator64() {
    free_all();
}

void slab_allocator64::return_slot(void *slot) {
    if (!slot) {
        return;
    }

    // this will throw if the slot isn't in any page's boundary
    const Page *page = find_owning_page(slot, m_page_head);

    if (const auto page_start = get_aligned_slot_base(page);
        (reinterpret_cast<char *>(slot) - reinterpret_cast<char *>(page_start)) % SLOT_SIZE != 0) {
        throw std::invalid_argument(POINTER_IS_NOT_SLOT);
    }

    void *temp = m_deallocated_slots_head;
    *reinterpret_cast<void **>(slot) = temp;
    m_deallocated_slots_head = slot;
}

void *slab_allocator64::request_slot() {
    if (m_deallocated_slots_head) {
        return pop_deallocated_slot();
    }

    if (void *free_bumper_slot = get_free_bumper_slot()) {
        if (Page *page = find_owning_page(free_bumper_slot, m_page_head); can_have_next_slot(page)) {
            page->m_free_bump = reinterpret_cast<char *>(free_bumper_slot) + SLOT_SIZE;
        } else {
            page->m_free_bump = nullptr;
        }

        return free_bumper_slot;
    }

    const auto page = static_cast<Page *>(allocate_page());
    void *requested_slot = page->m_free_bump;
    page->m_free_bump = reinterpret_cast<char *>(requested_slot) + SLOT_SIZE;
    return requested_slot;
}

void *slab_allocator64::pop_deallocated_slot() {
    if (m_deallocated_slots_head) {
        void *pop = m_deallocated_slots_head;
        //works on most platforms, but it can trip C++ object lifetime / aliasing rules.
        m_deallocated_slots_head = *reinterpret_cast<void **>(pop);
        return pop;
    }

    return nullptr;
}

void *slab_allocator64::get_free_bumper_slot() {
    if (m_current_page != nullptr && m_current_page->m_free_bump != nullptr) {
        return m_current_page->m_free_bump;
    }

    Page *page = m_page_head;

    do {
        if (page->m_free_bump != nullptr) {
            m_current_page = page;
            return page->m_free_bump;
        }

        page = page->m_next_page;
    } while (page != nullptr);

    return nullptr;
}

Page *slab_allocator64::find_owning_page(const void *slot, Page *p) {
    const auto slot_c = reinterpret_cast<const char *>(slot);

    for (Page *page = p; page != nullptr; page = page->m_next_page) {
        const auto page_start = static_cast<const char *>(get_aligned_slot_base(page));


        if (const char *page_end = reinterpret_cast<const char *>(page) + PAGE_SIZE;
            page_start <= slot_c && slot_c < page_end) {
            return page;
        }
    }

    throw std::invalid_argument(POINTER_IS_NOT_SLOT);
}

void *slab_allocator64::allocate_page() {
    void *block = std::malloc(PAGE_SIZE);

    if (block == nullptr) {
        throw std::bad_alloc{};
    }

    static_cast<Page *>(block)->m_next_page = nullptr;
    static_cast<Page *>(block)->m_free_bump = get_aligned_slot_base(static_cast<Page *>(block));


    if (m_current_page) {
        Page *previous_page = m_current_page;
        m_current_page = static_cast<Page *>(block);
        previous_page->m_next_page = m_current_page;
    } else {
        m_current_page = static_cast<Page *>(block);
    }

    return block;
}

bool slab_allocator64::can_have_next_slot(const Page *page) {
    if (!page || page->m_free_bump == nullptr) {
        return false;
    }

    const char *current_free = static_cast<char *>(page->m_free_bump);
    const char *page_end = reinterpret_cast<const char *>(page) + PAGE_SIZE;

    return (current_free + SLOT_SIZE <= page_end);
}

void slab_allocator64::free_page(Page *page) {
    if (page == nullptr) {
        return;
    }

    free_page(page->m_next_page);
    std::free(page);
}

void *slab_allocator64::get_aligned_slot_base(const Page *page) {
    return reinterpret_cast<void *>(
        reinterpret_cast<std::uintptr_t>((reinterpret_cast<const char *>(page) + sizeof(Page) + alignof(void *) - 1)) & ~(
            alignof(void *) - 1)
    );
}

void slab_allocator64::free_all() const {
    return free_page(m_page_head);
}
