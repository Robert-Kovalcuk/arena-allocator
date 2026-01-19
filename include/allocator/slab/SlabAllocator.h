#ifndef ALLOCATOR_SLABALLOCATOR_H
#define ALLOCATOR_SLABALLOCATOR_H
#include <algorithm>
#include <cstddef>
#include <cstdint> // Required for std::uintptr_t
#include <utility>
#include <cstdlib>
#include <new>
#include <stdexcept>

namespace slab_allocator {
    constexpr std::size_t PAGE_SIZE_DEFAULT = 4096;

    struct FreePointer {
        FreePointer *next = nullptr;
    };

    struct SlabPage {
        std::byte *m_current_bump = nullptr;
        SlabPage *m_next_page = nullptr;
    };

    template<typename T>
    struct SlabAllocator {
        SlabAllocator() {
            m_pages_head = allocate_page();
            m_pages_tail = m_pages_head;
        }

        ~SlabAllocator() {
            auto page = m_pages_head;

            while (page != nullptr) {
                const auto tmp = page->m_next_page;
                std::free(page);
                page = tmp;
            }
        }

        SlabAllocator(const SlabAllocator &other) = delete;

        SlabAllocator &operator=(const SlabAllocator &other) = delete;

        template<typename... Args>
        [[nodiscard]] T *make(Args &&... args) {
            const auto new_slot = get_new_slot();

            return ::new(new_slot) T(std::forward<Args>(args)...);
        }


        void destroy(T *ptr) noexcept {
            if (!ptr) return;

            if (
                const auto page = find_owning_page(ptr);
                page != nullptr &&
                (reinterpret_cast<std::uintptr_t>(ptr) - get_page_slots_base(page)) % slot_size() == 0
            ) {
                ptr->~T();
                reclaim(ptr);
            }
        }

    private:
        FreePointer *m_reclaimed_free_list = nullptr;
        SlabPage *m_pages_head = nullptr;
        SlabPage *m_pages_tail = nullptr;

        [[nodiscard]] SlabPage *find_owning_page(const void *ptr) const {
            const auto slot_c = static_cast<const std::byte *>(ptr);

            for (SlabPage *page = m_pages_head; page != nullptr; page = page->m_next_page) {
                const auto page_start = reinterpret_cast<const std::byte *>(get_page_slots_base(page));

                if (const auto page_end = reinterpret_cast<const std::byte *>(page) + PAGE_SIZE_DEFAULT;
                    page_start <= slot_c && slot_c < page_end) {
                    return page;
                }
            }

            return nullptr;
        }

        [[nodiscard]] void *get_new_slot() {
            if (m_reclaimed_free_list) {
                return pop_from_reclaimed_list();
            }

            if (page_tail_has_enough_space()) {
                const auto bump = m_pages_tail->m_current_bump;
                m_pages_tail->m_current_bump = reinterpret_cast<std::byte *>(
                    reinterpret_cast<std::uintptr_t>(bump) + slot_size());

                return bump;
            }

            const auto new_page = allocate_page();
            const auto old_page = m_pages_tail;
            old_page->m_next_page = new_page;
            m_pages_tail = new_page;

            const auto bump = m_pages_tail->m_current_bump;
            new_page->m_current_bump = reinterpret_cast<std::byte *>(
                reinterpret_cast<std::uintptr_t>(bump) + slot_size());
            return bump;
        }


        void reclaim(T *object) {
            ::new(object) FreePointer{};
            push_to_reclaimed_list(reinterpret_cast<FreePointer *>(object));
        }


        [[nodiscard]] static SlabPage *allocate_page() {
            const auto new_page_block = static_cast<SlabPage *>(std::malloc(PAGE_SIZE_DEFAULT));

            if (new_page_block == nullptr) {
                throw std::bad_alloc();
            }

            new_page_block->m_next_page = nullptr;
            new_page_block->m_current_bump = reinterpret_cast<std::byte *>(get_page_slots_base(new_page_block));

            return new_page_block;
        }


        [[nodiscard]] bool page_tail_has_enough_space() const noexcept {
            if (!m_pages_tail) {
                return false;
            }

            const auto page_slots_tail = reinterpret_cast<std::uintptr_t>(m_pages_tail->m_current_bump);

            return page_slots_tail + slot_size() <= reinterpret_cast<std::uintptr_t>(m_pages_tail) + PAGE_SIZE_DEFAULT;
        }


        [[nodiscard]] void *pop_from_reclaimed_list() noexcept {
            const auto pop = m_reclaimed_free_list;
            m_reclaimed_free_list = pop->next;

            return pop;
        }


        void push_to_reclaimed_list(FreePointer *free_pointer) noexcept {
            free_pointer->next = m_reclaimed_free_list;
            m_reclaimed_free_list = free_pointer;
        }


        [[nodiscard]] static std::uintptr_t get_page_slots_base(const SlabPage *page) noexcept {
            return align_up(reinterpret_cast<std::uintptr_t>(page) + sizeof(SlabPage), slot_align());
        }


        [[nodiscard]] static constexpr std::uintptr_t align_up(const std::uintptr_t address,
                                                               const std::size_t alignment) noexcept {
            const auto mask = alignment - 1;
            const std::uintptr_t aligned = (address + mask) & ~mask;

            return aligned;
        }


        [[nodiscard]] static constexpr std::size_t round_up(const size_t size, const std::size_t alignment) noexcept {
            const auto mask = alignment - 1;
            const std::size_t aligned = (size + mask) & ~mask;

            return aligned;
        }


        [[nodiscard]] static constexpr size_t slot_size() noexcept {
            return round_up(std::max(sizeof(T), sizeof(void *)), slot_align());
        }


        [[nodiscard]] static constexpr size_t slot_align() noexcept {
            return std::max(alignof(T), alignof(void *));
        }

        static_assert(slot_size() < PAGE_SIZE_DEFAULT);
        static_assert((slot_align() & (slot_align() - 1)) == 0);
        static_assert(slot_size() >= sizeof(FreePointer));
        static_assert(slot_size() % slot_align() == 0);
    };
}

#endif //ALLOCATOR_SLABALLOCATOR_H
