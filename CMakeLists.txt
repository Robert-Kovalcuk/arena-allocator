cmake_minimum_required(VERSION 4.1)
project(Allocator)

set(CMAKE_CXX_STANDARD 20)

add_executable(Allocator
        include/Arena.h
        src/Arena.cpp
        include/SlabAllocator64.h
        src/SlabAllocator64.cpp
        tests/test_slab_allocator64.cpp
        include/allocator/slab/SlabAllocator.h
        tests/slab_allocator_template_tests.cpp
)
