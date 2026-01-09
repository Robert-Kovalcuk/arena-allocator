#include <iostream>
#include <ostream>

#include "include/Arena.h"

int main() {
    auto arena = Arena{};

    void* p_1 = arena.alloc_bytes(320, 16);
    std::cout << p_1 << std::endl;
    void* p_2 = arena.alloc_bytes(320, 16);
    std::cout << p_2 << std::endl;
    void* p_3 = arena.alloc_bytes(320, 16);

    std::cout << p_3 << std::endl;

    return 0;
}
