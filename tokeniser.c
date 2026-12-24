/// @file tokeniser.c
/// @author Dzaky RAZZANSYAH
/// @brief Splits UQmakefile lines into tokens and checks their form
/// @ai Wrote Code
/// @ai Wrote Comments
/// @aitool Claude
/// @aidetails Claude wrote this file to replace course library code

#include "tokeniser.h"
#include <ctype.h>
#include <string.h>

static const char* const pipeSymbol = "=>";
static const char* const separators = "=:~";
static const char* const spaces = " \t\r\n\v\f";

/**
 * Check whether a text starts with the pipe symbol.
 * @param text - text to check
 * @return true if the pipe symbol is at the start of text
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
static bool starts_with_pipe(const char* text)
{
    return strncmp(text, pipeSymbol, strlen(pipeSymbol)) == 0;
}

/**
 * Split a line into tokens. Spaces separate tokens. The first separator
 * (=, : or ~) and every pipe symbol are tokens of their own and need no spaces
 * around them. A later separator is a normal character, so values such as
 * -std=gnu99 stay in one piece.
 * @param line - text to split
 * @return the tokens; the caller must free the list
 * @error Exits with status 3 if there is not enough memory
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
TokenList tokenise_line(const char* line)
{
    TokenList tokens = {0};
    bool separatorSeen = false;
    const char* position = line + strspn(line, spaces);

    while (*position != '\0') {
        size_t length = 0;
        if (starts_with_pipe(position)) {
            length = strlen(pipeSymbol);
        } else if (!separatorSeen && strchr(separators, *position) != NULL) {
            length = 1;
            separatorSeen = true;
        } else {
            size_t limit = strcspn(position, spaces);
            if (!separatorSeen) {
                limit = strcspn(position, "=:~ \t\r\n\v\f");
            }
            while (length < limit && !starts_with_pipe(position + length)) {
                length++;
            }
        }
        token_list_append(&tokens, position, length);
        position += length;
        position += strspn(position, spaces);
    }
    return tokens;
}

/**
 * Check whether a token is a name: a letter, then letters, digits and
 * underscores.
 * @param token - token to check
 * @return true if the token is a name
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
static bool is_name(const char* token)
{
    if (!isalpha((unsigned char)token[0])) {
        return false;
    }
    for (size_t i = 1; token[i] != '\0'; i++) {
        if (!isalnum((unsigned char)token[i]) && token[i] != '_') {
            return false;
        }
    }
    return true;
}

/**
 * Check whether a token can be the file name of a target.
 * @param token - token to check
 * @return true if the token is a file name in the current directory
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
static bool is_file_name(const char* token)
{
    return token[0] != '\0' && strpbrk(token, ":=>/#$") == NULL;
}

/**
 * Check whether a token is an argument: a plain word, or a variable such as
 * $NAME.
 * @param token - token to check
 * @return true if the token is an argument
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
static bool is_argument(const char* token)
{
    return token[0] == '$' ? is_name(token + 1) : strchr(token, '>') == NULL;
}

/**
 * Check whether all tokens from a position are arguments.
 * @param tokens - tokens to check
 * @param first - position of the first token to check
 * @return true if all of them are arguments, also if there are none
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
static bool are_arguments(const TokenList* tokens, size_t first)
{
    for (size_t i = first; i < tokens->count; i++) {
        if (!is_argument(tokens->items[i])) {
            return false;
        }
    }
    return true;
}

/**
 * Check whether a line has the form: name = argument...
 * @param tokens - tokens of the line
 * @return true if the line defines a variable
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
bool is_variable_definition(const TokenList* tokens)
{
    return tokens->count >= 2 && is_name(tokens->items[0])
            && strcmp(tokens->items[1], "=") == 0 && are_arguments(tokens, 2);
}

/**
 * Check whether a line has the form: file : argument...
 * @param tokens - tokens of the line
 * @return true if the line defines the dependencies of a file
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
bool is_dependency_definition(const TokenList* tokens)
{
    return tokens->count >= 2 && is_file_name(tokens->items[0])
            && strcmp(tokens->items[1], ":") == 0 && are_arguments(tokens, 2);
}

/**
 * Check whether a line has the form: name ~ command [=> command]...
 * where every command has at least one argument.
 * @param tokens - tokens of the line
 * @return true if the line defines a phony target
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
bool is_phony_definition(const TokenList* tokens)
{
    if (tokens->count < 2 || !is_name(tokens->items[0])
            || strcmp(tokens->items[1], "~") != 0) {
        return false;
    }

    bool commandIsEmpty = true;
    for (size_t i = 2; i < tokens->count; i++) {
        const char* token = tokens->items[i];
        if (starts_with_pipe(token)) {
            if (commandIsEmpty) {
                return false;
            }
            commandIsEmpty = true;
        } else if (!is_argument(token)) {
            return false;
        } else {
            commandIsEmpty = false;
        }
    }
    return !commandIsEmpty;
}
