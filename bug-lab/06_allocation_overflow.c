#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

int main(void)
{
    const size_t element_count = SIZE_MAX / sizeof(uint16_t) + 5;
    const size_t allocation_size = element_count * sizeof(uint16_t);
    uint16_t *elements = malloc(allocation_size);
    if (elements == NULL) {
        return 1;
    }

    elements[4] = 0xBEEF;
    free(elements);
    return 0;
}
