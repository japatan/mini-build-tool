/// @file tokenlist.h
/// @author Dzaky RAZZANSYAH
/// @brief A growing list of words, used for lines, values and commands
/// @ai Wrote Code
/// @ai Wrote Comments
/// @aitool Claude
/// @aidetails Claude wrote this file to replace course library code

#ifndef TOKENLIST_H
#define TOKENLIST_H

#include <stddef.h>

/**
 * Type to store a list of words. A list filled with zeros is an empty list.
 * @ai Wrote Code
 * @aitool Claude
 * @aidetails Claude wrote this type definition
 */
typedef struct {
    char** items; ///< The words, each in its own memory
    size_t count; ///< Number of words in the list
    size_t capacity; ///< Number of words that fit before items must grow
} TokenList;

void token_list_append(TokenList* list, const char* text, size_t length);
void token_list_append_from(
        TokenList* list, const TokenList* source, size_t first);
void token_list_free(TokenList* list);

#endif // TOKENLIST_H
