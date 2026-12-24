/// @file uqmakefile.c
/// @author Dzaky RAZZANSYAH
/// @brief Implementation of UQmakefile data structure operations
/// @ai Wrote Code
/// @aitool Claude

#include "uqmakefile.h"
#include <stdlib.h>

const UQmakefile emptyUQmakefile = {.variables = NULL,
        .numVariables = 0,
        .deps = NULL,
        .numDeps = 0,
        .phonies = NULL,
        .numPhonies = 0};

/// @fn free_uqmakefile(UQmakefile)
/// Free all memory associated with a parsed UQmakefile, including all
/// variable names, variable values, target names, dependencies and
/// phony target pipelines.
///
/// @param makefile - the UQmakefile whose memory is to be freed
/// @ai Wrote Code
/// @aidetails Claude wrote this function
void free_uqmakefile(UQmakefile makefile)
{
    // Free each variable's name, value and raw value
    for (size_t i = 0; i < makefile.numVariables; i++) {
        free(makefile.variables[i].name);
        token_list_free(&makefile.variables[i].value);
        token_list_free(&makefile.variables[i].rawValue);
    }
    free(makefile.variables);

    // Free each dependency's target name and dependency list
    for (size_t i = 0; i < makefile.numDeps; i++) {
        free(makefile.deps[i].target);
        token_list_free(&makefile.deps[i].deps);
    }
    free(makefile.deps);

    // Free each phony target's name and pipeline
    for (size_t i = 0; i < makefile.numPhonies; i++) {
        free(makefile.phonies[i].name);
        token_list_free(&makefile.phonies[i].pipeline);
    }
    free(makefile.phonies);
}
