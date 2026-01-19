# Allocator

A collection of high-performance memory allocators implemented in C++20.

## Overview

This repository contains several memory allocation strategies designed for different use cases:

- **Arena Allocator**: A fast linear allocator that allocates memory from a fixed-size buffer. Ideal for short-lived objects with the same lifetime.
- **Slab Allocator (64-byte)**: A specialized slab allocator for fixed-size 64-byte blocks.
- **Generic Slab Allocator**: A template-based slab allocator (`SlabAllocator<T>`) that manages objects of type `T`.

## Requirements

- **C++ Compiler**: Must support C++20 (e.g., GCC 10+, Clang 10+, or MSVC 2019+).
- **CMake**: Version 4.1 or higher is recommended (based on `CMakeLists.txt`).

## Setup and Build

To build the project, use the following commands from the project root:

```powershell
# Create a build directory
mkdir build
cd build

# Configure the project
cmake ..

# Build the project
cmake --build .
```

## Running the Application/Tests

The current build configuration produces a single executable named `Allocator` which runs the unit tests for the slab allocator.

```powershell
# From the build directory
./Allocator
```

## Project Structure

- `include/`: Header files.
    - `Arena.h`: Interface for the Arena allocator.
    - `SlabAllocator64.h`: Interface for the 64-byte slab allocator.
    - `allocator/slab/SlabAllocator.h`: Template-based slab allocator.
- `src/`: Source files.
    - `Arena.cpp`: Implementation of the Arena allocator.
    - `SlabAllocator64.cpp`: Implementation of the 64-byte slab allocator.
- `tests/`: Test suite.
    - `test_slab_allocator64.cpp`: Unit tests and entry point for the `Allocator` executable.

# SlabAllocator<T> (Phase 1)

A fixed-size (per-`T`) slab allocator that provides fast allocation via a bump pointer and fast reuse via a reclaimed free-list.

## API
- `T* make(Args&&...)`: allocates one slot and constructs `T` via placement-new.
- `void destroy(T*) noexcept`: if the pointer is recognized as a slot owned by this allocator, calls `T` destructor and reclaims the slot; otherwise does nothing.
- Copy/assign disabled. Destructor frees all pages.

## Design
- Memory is acquired in fixed pages (`PAGE_SIZE_DEFAULT`, currently 4096 bytes) using `malloc`.
- Each page contains a small header (`SlabPage`) followed by an aligned slot region.
- Allocation:
  1) If reclaimed list is non-empty, pop one slot (LIFO) and use it.
  2) Otherwise, allocate from the current page using a bump pointer.
  3) If the current page has no room, allocate a new page and continue.
- Reclaim:
  - `destroy()` places a `FreePointer` into the slot and pushes it onto the reclaimed list (LIFO).

## Slot layout / invariants
- `slot_align = max(alignof(T), alignof(void*))`
- `slot_size  = round_up(max(sizeof(T), sizeof(void*)), slot_align)`
- Slots start at `align_up(page + sizeof(SlabPage), slot_align)`
- Phase-1 constraint: `slot_size < PAGE_SIZE_DEFAULT`

## Validity checks in destroy()
A pointer is reclaimed only if:
1) It falls within the slot region of some owned page, and
2) Its offset from the first slot base is a multiple of `slot_size`.

If either check fails, `destroy()` does nothing.

## Complexity
- `make()`: O(1) typical; occasional O(1) page allocation.
- `destroy()`: O(#pages) due to linear `find_owning_page()`.

## Fragmentation
- Internal fragmentation: `slot_size - sizeof(T)`
- External fragmentation: avoided within this size-class; freed slots are reused from the reclaimed list.

## Non-goals / undefined behavior
- Not thread-safe.
- Double-free of the same pointer is undefined behavior.

