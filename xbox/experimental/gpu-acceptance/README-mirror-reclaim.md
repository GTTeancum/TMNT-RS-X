# Retired idle mirror planning helper

This is a pure, standalone source planner plus synthetic negative tests. It
does not touch the renderer, allocate or release a GPU page, start an emulator,
or change the shipping build.

The caller presents an entire completed draw queue and a truthful snapshot of
texture-mirror ownership, projected page-rounded new charges, and actual free
bytes. The planner accounts for all old resident bytes, including protected or
invalidated entries, the resident auxiliary page, and all fresh charges before
crediting any plan. It can propose only retired, unselected, unleased, valid
resident mirrors, deterministically bounded to 16. A failed proposal never
returns a partial eviction list. The resource budget and floor are caller inputs;
this helper does not authorize weakening them.

Before anything is released, the caller must revalidate retirement, current draw
selection, source generation, and each exact victim identity. Only real measured
room after actual safe release can satisfy the eventual reserve. Current/front
pages, pinned textures, and original inputs stay owned; declared allocator
pressure does not prove that a contiguous allocation is possible.

```sh
cc -std=c11 -pedantic -Wall -Wextra -Werror test-mirror-reclaim.c -o /tmp/test-mirror-plan
/tmp/test-mirror-plan
```

No authentic game data or claimed device measurements are part of the tests.
