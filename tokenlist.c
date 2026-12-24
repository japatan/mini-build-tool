/// @file tokenlist.c
/// @author Dzaky RAZZANSYAH
/// @brief A growing list of words, used for lines, values and commands
/// @ai Wrote Code
/// @ai Wrote Comments
/// @aitool Claude
/// @aidetails Claude wrote this file to replace course library code

#include "tokenlist.h"
#include "memory.h"
#include <stdlib.h>
#include <string.h>

static const size_t initialCapacity = 8;

/**
 * Add a copy of a word to the end of a list.
 * @param list - list to change
 * @param text - start of the word
 * @param length - number of characters in the word
 * @error Exits with status 3 if there is not enough memory
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
void token_list_append(TokenList* list, const char* text, size_t length)
{
    if (list->count == list->capacity) {
        list->capacity
                = list->capacity == 0 ? initialCapacity : list->capacity * 2;
        list->items = resize_or_exit(
                list->items, list->capacity * sizeof(list->items[0]));
    }
    list->items[list->count++] = copy_text_or_exit(text, length);
}

/**
 * Add copies of the words of another list to the end of a list.
 * @param list - list to change
 * @param source - list to copy from, not the same list
 * @param first - position of the first word to copy
 * @error Exits with status 3 if there is not enough memory
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
void token_list_append_from(
        TokenList* list, const TokenList* source, size_t first)
{
    for (size_t i = first; i < source->count; i++) {
        token_list_append(list, source->items[i], strlen(source->items[i]));
    }
}

/**
 * Free all words of a list. The list is empty afterwards and can be used again.
 * @param list - list to free
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
void token_list_free(TokenList* list)
{
    for (size_t i = 0; i < list->count; i++) {
        free(list->items[i]);
    }
    free(list->items);
    *list = (TokenList) {0};
}
