#include <errno.h>
#include <stddef.h>
#include <stdint.h>

extern unsigned char __heap_start, __heap_end;

void *_sbrk(ptrdiff_t increment)
{
    static uintptr_t cursor;
    const uintptr_t start = (uintptr_t)&__heap_start;
    const uintptr_t end = (uintptr_t)&__heap_end;
    if (cursor == 0) {
        cursor = start;
    }

    const uintptr_t previous = cursor;
    if (increment >= 0) {
        if ((uintptr_t)increment > end - cursor) {
            errno = ENOMEM;
            return (void *)-1;
        }
        cursor += (uintptr_t)increment;
    } else {
        const uintptr_t shrink = 0u - (uintptr_t)increment;
        if (shrink > cursor - start) {
            errno = ENOMEM;
            return (void *)-1;
        }
        cursor -= shrink;
    }
    return (void *)previous;
}
