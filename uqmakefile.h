/// @file uqmakefile.h
/// @author Dzaky RAZZANSYAH
/// @brief Data structures for storing a parsed UQmakefile
/// @ai Wrote Code
/// @aitool Claude

#ifndef UQMAKEFILE_H
#define UQMAKEFILE_H

#include "tokenlist.h"
#include <stdbool.h>
#include <stddef.h>

/**
 * Type to store a single variable definition line from a UQmakefile,
 * e.g. WARNINGS = -Wall $EXTRA
 * @ai Wrote Code
 * @aidetails Claude wrote this type definition
 */
typedef struct {
    char* name; ///< Variable name, e.g. "WARNINGS"
    TokenList value; ///< Current expanded value
    TokenList rawValue; ///< Original unexpanded tokens from the file
    bool defined; ///< True once value is set; the file may define it later
    int fileOrder; ///< Line order in the file, for processing in sequence
} Variable;

/**
 * Type to store a single dependency definition line from a UQmakefile,
 * e.g. parser.o : parser.c parser.h
 * @ai Wrote Code
 * @aidetails Claude wrote this type definition
 */
typedef struct {
    char* target; ///< Target filename, e.g. "parser.o"
    TokenList deps; ///< Dependency arguments, expanded before first use
    bool expanded; ///< True once variable expansion has been performed
    bool building; ///< True while this target is built, to detect loops
    int fileOrder; ///< Line order in the file, for processing in sequence
} Dependency;

/**
 * Type to store a single phony target definition line from a UQmakefile,
 * e.g. count ~ cat $SOURCES => wc -l
 * @ai Wrote Code
 * @aidetails Claude wrote this type definition
 */
typedef struct {
    char* name; ///< Phony target name, e.g. "count"
    TokenList pipeline; ///< Command pipeline tokens, expanded before first use
    bool expanded; ///< True once variable expansion has been performed
    int fileOrder; ///< Line order in the file, for processing in sequence
} PhonyTarget;

/**
 * Type to store a fully parsed UQmakefile, holding all three kinds of
 * lines found in the file
 * @ai Wrote Code
 * @aidetails Claude wrote this type definition
 */
typedef struct {
    Variable* variables; ///< Array of variable definitions
    size_t numVariables; ///< Number of variable definitions
    Dependency* deps; ///< Array of dependency definitions
    size_t numDeps; ///< Number of dependency definitions
    PhonyTarget* phonies; ///< Array of phony target definitions
    size_t numPhonies; ///< Number of phony target definitions
} UQmakefile;

extern const UQmakefile emptyUQmakefile;

void free_uqmakefile(UQmakefile makefile);

#endif // UQMAKEFILE_H
