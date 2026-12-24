/// @file memory.c
/// @author Dzaky RAZZANSYAH
/// @brief Memory allocation helpers that stop the program when memory runs out
/// @ai Wrote Code
/// @ai Wrote Comments
/// @aitool Claude
/// @aidetails Claude wrote this file to replace course library code

#include "memory.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const int exitOutOfMemory = 3;

/**
 * Allocate memory, or change the size of an allocated block.
 * @param memory - block to resize, or NULL for a new one
 * @param size - number of bytes needed, more than 0
 * @return the resized block
 * @error Exits with status 3 if there is not enough memory
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
void* resize_or_exit(void* memory, size_t size)
{
    void* resized = realloc(memory, size);
    if (resized == NULL) {
        fprintf(stderr, "uqmakelite: out of memory\n");
        exit(exitOutOfMemory);
    }
    return resized;
}

/**
 * Copy the start of a text into new memory.
 * @param text - text to copy from
 * @param length - number of characters to copy
 * @return newly allocated, null-terminated copy
 * @error Exits with status 3 if there is not enough memory
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
char* copy_text_or_exit(const char* text, size_t length)
{
    char* copy = resize_or_exit(NULL, length + 1);
    memcpy(copy, text, length);
    copy[length] = '\0';
    return copy;
}
