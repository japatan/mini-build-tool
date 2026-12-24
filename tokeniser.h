/// @file tokeniser.h
/// @author Dzaky RAZZANSYAH
/// @brief Splits UQmakefile lines into tokens and checks their form
/// @ai Wrote Code
/// @ai Wrote Comments
/// @aitool Claude
/// @aidetails Claude wrote this file to replace course library code

#ifndef TOKENISER_H
#define TOKENISER_H

#include "tokenlist.h"
#include <stdbool.h>

TokenList tokenise_line(const char* line);
bool is_variable_definition(const TokenList* tokens);
bool is_dependency_definition(const TokenList* tokens);
bool is_phony_definition(const TokenList* tokens);

#endif // TOKENISER_H
