# Native Mod discovery and guest arena diagnostics

The optional exports in [`runtime/mod_native_resources.h`](../runtime/mod_native_resources.h) keep the v13 and v17
`RmHostApi` layouts unchanged. Resolve the exports on the host process, using `GetProcAddress(GetModuleHandleW(NULL), ...)`
on Windows or `dlsym(RTLD_DEFAULT, ...)` on Linux. Check for the symbol before calling it.

### `rm_native_query_interface`

A native Mod can export `rmod_query_interface(const char *name, uint32_t abi)` to publish its own APIs. For example,
Hunter Wardrobe publishes `wardrobe.selection`, and Anime Toon publishes `anime-toon.register`. A provider returns
the header of a static, immutable table with the requested name and ABI, or `NULL`. It should only select a table
in this callback. Nested lookups from the provider's query callback return `NULL`.

The consumer fills `RmInterfaceQuery` with its size, query version `1`, the provider's manifest ID, the interface
name and ABI, and the minimum table size it needs. The host consults a native provider only after successful
initialization while it is active and its callbacks are enabled. It checks the returned ABI and table size.
A missing provider, an unsupported request, or shutdown returns `NULL`.

Use the returned table synchronously on the game thread and look it up again before using it in another callback.
The provider owns the table and specifies the behavior of its functions. A direct call through the table does not
create a host hook context. Declare a manifest dependency if the provider must be available during `rmod_init`.

### `rm_native_guest_arena_stats`

Initialize `RmGuestArenaStats` with its size and version `1`. The export returns `0` and fills the supported
prefix with the numbers of live and free blocks, their total sizes, and the largest reusable block. All counts
cover the Runtime Mods arena across Mods and include the allocator's 64-byte rounding. Unallocated space in the
shared HLE heap, allocations by other HLE users, and GPU memory are outside the snapshot. It returns `-1` without
writing the output for an unsupported version or short buffer.
