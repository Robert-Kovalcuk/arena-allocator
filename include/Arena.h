#ifndef ALLOCATOR_ARENA_H
#define ALLOCATOR_ARENA_H
#include <cstddef>
#include <cstdint>
#include <cstdlib>

constexpr std::size_t ARENA_SIZE = 1024;
constexpr auto ARENA_OUT_OF_MEMORY = "Not enough memory";
constexpr auto WRONG_ALIGNMENT = "Alignment can not be 0 or not be a power of two.";

struct Arena {
    Arena();
    ~Arena();

    Arena(const Arena&) = delete;
    Arena& operator=(const Arena&) = delete;

    Arena(Arena&&) noexcept;
    Arena& operator=(Arena&&) noexcept;

    static std::size_t max_size() noexcept {
        return ARENA_SIZE;
    };

    void* alloc_bytes(std::size_t requested_size, std::size_t requested_alignment);
    [[nodiscard]] std::size_t used() const noexcept;
    void reset() noexcept;

private:
    std::size_t m_offset = 0;
    std::size_t m_used = 0;
    std::byte* m_buffer = nullptr;

    std::size_t get_closest_aligned_offset(std::size_t requested_alignment);
};

#endif