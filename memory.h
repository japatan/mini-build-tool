/// @file memory.h
/// @author Dzaky RAZZANSYAH
/// @brief Memory allocation helpers that stop the program when memory runs out
/// @ai Wrote Code
/// @ai Wrote Comments
/// @aitool Claude
/// @aidetails Claude wrote this file to replace course library code

#ifndef MEMORY_H
#define MEMORY_H

#include <stddef.h>

void* resize_or_exit(void* memory, size_t size);
char* copy_text_or_exit(const char* text, size_t length);

#endif // MEMORY_H
