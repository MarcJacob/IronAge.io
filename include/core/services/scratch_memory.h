// Declaration file for the scratch memory provider core program service.
// Used to easily get our hands on some dynamically-sized scratch memory with a specific scoped lifetime.

#ifndef CORE_SERVICE_SCRATCH_MEMORY_INCLUDED
#define CORE_SERVICE_SCRATCH_MEMORY_INCLUDED

#include "../std_types.h"
#include "../memory.h"

// The pointer is per-thread: each thread using scratch memory binds its own service (own provider, own latest allocation).
extern thread_local struct CORE_SERVICE_SCRATCH_MEMORY
{
    // Size of the default provider every program binds. Programs running the simulation must get the same usable capacity.
    static constexpr ui64 DEFAULT_PROVIDER_SIZE = MiB(1);

    // Alignment of SCRATCH_ALLOC. Provider memory should start on it, so that capacity doesn't depend on where it sits.
    static constexpr ui32 DEFAULT_ALIGN = 16;

    // Used as a header to any scratch memory allocation, right before the returned memory.
    // Allows knowing how much to free, in which arena, and what allocation to restore on free.
    // Pointers are widened to 8 bytes so the header is 32 bytes on every target (same usable capacity everywhere).
    struct alignas(16) allocation
    {
        union { mem_arena* arena; ui64 _arena_storage; };           // Arena the allocation came from. Rewound on free, even if it isn't the provider anymore.
        union { allocation* _previous; ui64 _previous_storage; };   // Previous allocation, if any.
                                                                    // Restored as "current" allocation when this one is freed.
        ui32 size;              // Allocation byte size, pushes included.
        ui32 padding;           // Alignment bytes skipped before the header. Freed along with the allocation.
    };
    static_assert(sizeof(allocation) == 32, "Scratch allocation header must be the same size on every target.");

    mem_arena* provider; // Current provider for scratch memory requests.
    allocation* current_alloc; // Latest allocation.
                                      
} *_CORE_SERVICE_SCRATCH_MEMORY_PTR;

// Sets the new memory provider for the scratch memory service.
// Returns the previous provider, if any. The previous provider MUST be reinstated once the new one
// goes out of scope.
static inline mem_arena* SCRATCH_SET_MEM(mem_arena* new_provider)
{
    mem_arena* prev = _CORE_SERVICE_SCRATCH_MEMORY_PTR->provider;
    _CORE_SERVICE_SCRATCH_MEMORY_PTR->provider = new_provider;

    return prev;
}

// Allocates memory from the currently set scratch memory provider, aligned on align (power of 2).
static inline ui8* SCRATCH_ALLOC_ALIGNED(ui32 size, ui32 align)
{
    mem_arena* arena = _CORE_SERVICE_SCRATCH_MEMORY_PTR->provider;
    ASSERT(arena != nullptr);
    ASSERT(align > 0 && (align & (align - 1)) == 0);

    // The header sits right before the returned memory, so that memory must be aligned at least as much as the header.
    if (align < alignof(CORE_SERVICE_SCRATCH_MEMORY::allocation)) align = alignof(CORE_SERVICE_SCRATCH_MEMORY::allocation);

    // Leave room for the header, then advance to the alignment boundary.
    ui8* tip = mem_arena_get_next_alloc(*arena);
    ui32 padding = ((iptr)tip + sizeof(CORE_SERVICE_SCRATCH_MEMORY::allocation)) % align;
    if (padding > 0) padding = align - padding;

    ui8* allocation = (ui8*)arena->alloc(padding + sizeof(CORE_SERVICE_SCRATCH_MEMORY::allocation) + size, 1);
    ASSERT(allocation != nullptr);

    // Fill in allocation info in the header part.
    auto* allocHeader = (CORE_SERVICE_SCRATCH_MEMORY::allocation*)(allocation + padding);
    allocHeader->arena = arena;
    allocHeader->_previous = _CORE_SERVICE_SCRATCH_MEMORY_PTR->current_alloc;
    allocHeader->size = size;
    allocHeader->padding = padding;

    _CORE_SERVICE_SCRATCH_MEMORY_PTR->current_alloc = allocHeader;

    return ((ui8*)allocHeader + sizeof(CORE_SERVICE_SCRATCH_MEMORY::allocation));
}

// Allocates memory from the currently set scratch memory provider, aligned on CORE_SERVICE_SCRATCH_MEMORY::DEFAULT_ALIGN.
static inline ui8* SCRATCH_ALLOC(ui32 size)
{
    return SCRATCH_ALLOC_ALIGNED(size, CORE_SERVICE_SCRATCH_MEMORY::DEFAULT_ALIGN);
}

// Adds push_size bytes right after the end of a previously allocated scratch memory pointer, in the arena it came from
// (even if the provider changed since). Returns the added memory, or nullptr if the arena can't fit it (nothing changes then).
// The passed pointer MUST be the latest allocation !
// Useful to get more memory without tying it to a separate scoped allocation.
static inline ui8* SCRATCH_PUSH(void* mem, ui32 push_size)
{
    auto* allocStruct = (CORE_SERVICE_SCRATCH_MEMORY::allocation*)((ui8*)mem - sizeof(CORE_SERVICE_SCRATCH_MEMORY::allocation));
    ASSERT(allocStruct == _CORE_SERVICE_SCRATCH_MEMORY_PTR->current_alloc);

    // Nothing else may have been allocated from that arena since, or the added memory wouldn't follow the allocation.
    mem_arena* arena = allocStruct->arena;
    ui8* allocEnd = (ui8*)mem + allocStruct->size;
    ASSERT(mem_arena_get_next_alloc(*arena) == allocEnd);

    if (arena->mem_size - arena->allocated_count < push_size) return nullptr;

    arena->allocated_count += push_size;
    allocStruct->size += push_size;

    return allocEnd;
}

// Frees a previously allocated scratch memory pointer.
// MUST be the latest allocation !
static inline void SCRATCH_FREE(void* mem)
{
    auto* allocStruct = (CORE_SERVICE_SCRATCH_MEMORY::allocation*)((ui8*)mem - sizeof(CORE_SERVICE_SCRATCH_MEMORY::allocation));
    ASSERT(allocStruct == _CORE_SERVICE_SCRATCH_MEMORY_PTR->current_alloc);

    // Rewind the arena the allocation came from (not necessarily the current provider), alignment padding included.
    mem_arena* arena = allocStruct->arena;
    arena->allocated_count = ((ui8*)allocStruct - arena->mem_start) - allocStruct->padding;

    // Restore previous allocation if any.
    _CORE_SERVICE_SCRATCH_MEMORY_PTR->current_alloc = allocStruct->_previous;
}

#endif // CORE_SERVICE_SCRATCH_MEMORY_INCLUDED

