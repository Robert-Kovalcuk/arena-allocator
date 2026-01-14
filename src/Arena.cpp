#include "../include/Arena.h"

#include <stdexcept>

Arena::Arena() {
    m_buffer = static_cast<std::byte*>(std::malloc(ARENA_SIZE));
    if (!m_buffer) throw std::bad_alloc{};
}

Arena::~Arena() {
    std::free(m_buffer);
}

Arena::Arena(Arena&& other) noexcept
: m_buffer(other.m_buffer)
, m_used(other.m_used)
, m_offset(other.m_offset)
{
    other.m_buffer = nullptr;
    other.m_used = 0;
    other.m_offset = 0;
}

Arena& Arena::operator=(Arena&& other) noexcept {
    if (this != &other) {
        std::free(m_buffer);

        m_buffer = other.m_buffer;
        m_used   = other.m_used;
        m_offset = other.m_offset;

        other.m_buffer = nullptr;
        other.m_used = 0;
        other.m_offset = 0;
    }
    return *this;
}

void* Arena::alloc_bytes(const std::size_t requested_size, const std::size_t requested_alignment) {
    const auto aligned_offset = get_closest_aligned_offset(requested_alignment);

    if (aligned_offset + requested_size > ARENA_SIZE) {
        throw std::out_of_range(ARENA_OUT_OF_MEMORY);
    }

    const auto allocated_bytes = m_buffer + aligned_offset;

    m_offset = aligned_offset;
    m_offset += requested_size;
    m_used = m_offset;

    return allocated_bytes;
}

std::size_t Arena::get_closest_aligned_offset(const std::size_t requested_alignment) {
    if (requested_alignment > alignof(std::max_align_t) || requested_alignment == 0 || (requested_alignment & (requested_alignment - 1)) != 0) {
        throw std::out_of_range(WRONG_ALIGNMENT);
    }

    const auto current_address = reinterpret_cast<std::uintptr_t>(m_buffer + m_offset);

    if (const auto remainder = current_address % requested_alignment; remainder != 0) {
        return m_offset + requested_alignment - remainder;
    }

    return m_offset;
}

[[nodiscard]] std::size_t Arena::used() const noexcept {
    return m_used;
}

void Arena::reset() noexcept {
    m_used = 0;
    m_offset = 0;
}