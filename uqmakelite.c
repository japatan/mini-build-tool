/// @file uqmakelite.c
/// @author Dzaky RAZZANSYAH
/// @brief Main program for uqmakelite - a simplified make utility
/// @ai Wrote Code
/// @aitool Claude

// For pipe2()
#define _GNU_SOURCE

#include "memory.h"
#include "tokeniser.h"
#include "tokenlist.h"
#include "uqmakefile.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

// Number of default variable definitions
const int numDefaultVars = 4;
const int exitUsage = 1;
const int exitFileError = 4;
const int exitFormatError = 5;
const int exitVarError = 10;
const int exitNoTargets = 9;
const int exitFileNotFound = 11;
const int exitTargetNotFound = 20;
const int exitSignalled = 99;
const int exitExecFailed = 98;
const int exitPipelineInvalid = 15;
const int exitPipelineError = 16;
const int exitInterrupted = 13;
const int waitOneSec = 1;
const long nanosPerSecond = 1000000000;

/// Global flag set to 1 when SIGINT is received. A signal handler may write
/// this type safely.
/// @ai Wrote Code
/// @aidetails Claude wrote this global variable
volatile sig_atomic_t interrupted = 0;

// Usage error message
const char* const usageMsg
        = "Usage: uqmakelite [--test] [--uqmakefile filename]"
          " [var=value]... [target]...\n";

/**
 * Type to store parsed command line arguments
 * @ai Wrote Code
 * @aidetails Claude wrote this type definition
 */
typedef struct {
    bool test; ///< True if --test flag was given
    const char* makefileName; ///< UQmakefile name, or "UQmakefile" if not given
    char** varDefs; ///< Array of var=value strings from command line
    int numVarDefs; ///< Number of var=value arguments
    char** targets; ///< Array of target names from command line
    int numTargets; ///< Number of target arguments
} Parameters;

// Forward declaration needed because build_dependencies calls build_target
// which is defined after it
bool build_target(const char* target, UQmakefile* makefile, Parameters params);

/**
 * Print usage error message to stderr and exit with status 1.
 * @error Always exits with status 1 - never returns
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
void usage_error(void)
{
    fprintf(stderr, "%s", usageMsg);
    exit(exitUsage);
}

/**
 * Read the command line. Options come first, then variable definitions and
 * target names in any order.
 * @param argc - number of command line arguments
 * @param argv - array of command line argument strings
 * @return the settings; the caller must free the two arrays in it
 * @error Exits with status 1 if the command line is invalid
 * @ai Wrote Code
 * @aidetails Adapted from A1 parse_command_line by Peter Sutton
 */
Parameters parse_command_line(int argc, char** argv)
{
    Parameters params = {.makefileName = "UQmakefile"};
    bool fileNameGiven = false;
    int index = 1;

    for (; index < argc && strncmp(argv[index], "--", 2) == 0; index++) {
        const char* option = argv[index];
        if (strcmp(option, "--test") == 0 && !params.test) {
            params.test = true;
        } else if (strcmp(option, "--uqmakefile") == 0 && !fileNameGiven
                && index + 1 < argc && argv[index + 1][0] != '\0') {
            fileNameGiven = true;
            index++;
            params.makefileName = argv[index];
        } else {
            usage_error();
        }
    }
    if (index >= argc) {
        return params;
    }

    for (int i = index; i < argc; i++) {
        if (argv[i][0] == '\0') {
            usage_error();
        }
    }

    // All that is left could be of one kind, so make both arrays large enough
    size_t arraySize = (size_t)(argc - index) * sizeof(char*);
    params.varDefs = resize_or_exit(NULL, arraySize);
    params.targets = resize_or_exit(NULL, arraySize);
    for (; index < argc; index++) {
        if (strchr(argv[index], '=') == NULL) {
            params.targets[params.numTargets++] = argv[index];
        } else {
            params.varDefs[params.numVarDefs++] = argv[index];
        }
    }
    return params;
}

/**
 * Check that the uqmakefile can be opened for reading.
 * Exits with status 4 if the file cannot be opened.
 * @param filename - path to the uqmakefile to open
 * @return open FILE* ready for reading
 * @error Exits with status 4 if file cannot be opened
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
FILE* open_makefile(const char* filename)
{
    FILE* file = fopen(filename, "r");
    if (!file) {
        fprintf(stderr, "uqmakelite: unable to read from file \"%s\"\n",
                filename);
        exit(exitFileError);
    }
    return file;
}

/**
 * Check validity of all var=value definitions given on the command line.
 * Prints an error for each invalid definition then exits with status 10
 * if any are found.
 * @param params - parsed command line parameters
 * @error Exits with status 10 if any var=value definition is invalid
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
void check_cmdline_vars(Parameters params)
{
    bool anyInvalid = false;

    for (int i = 0; i < params.numVarDefs; i++) {
        TokenList tokens = tokenise_line(params.varDefs[i]);
        if (!is_variable_definition(&tokens)) {
            fprintf(stderr,
                    "uqmakelite: definition of variable not valid:"
                    " \"%s\"\n",
                    params.varDefs[i]);
            anyInvalid = true;
        }
        token_list_free(&tokens);
    }
    if (anyInvalid) {
        exit(exitVarError);
    }
}

/**
 * Check if a target name already exists in the makefile's dependency
 * or phony target arrays.
 * @param makefile - the makefile to search
 * @param name - the target name to look for
 * @return true if the name already exists, false otherwise
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
bool is_duplicate_target(UQmakefile makefile, const char* name)
{
    for (size_t i = 0; i < makefile.numDeps; i++) {
        if (strcmp(makefile.deps[i].target, name) == 0) {
            return true;
        }
    }
    for (size_t i = 0; i < makefile.numPhonies; i++) {
        if (strcmp(makefile.phonies[i].name, name) == 0) {
            return true;
        }
    }
    return false;
}

/**
 * Store a valid variable definition into the makefile struct.
 * @param makefile - the makefile to add the variable to
 * @param tokens - tokenised line: name first, value from the third token on
 * @param lineNum - line number in the file for ordering
 * @return updated makefile with variable added
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
UQmakefile store_variable(
        UQmakefile makefile, const TokenList* tokens, int lineNum)
{
    // The value stays undefined until all lines are read and expanded in order
    Variable var = {.fileOrder = lineNum};
    var.name = copy_text_or_exit(tokens->items[0], strlen(tokens->items[0]));
    token_list_append_from(&var.rawValue, tokens, 2);
    makefile.variables = resize_or_exit(
            makefile.variables, (makefile.numVariables + 1) * sizeof(Variable));
    makefile.variables[makefile.numVariables++] = var;
    return makefile;
}

/**
 * Store a valid dependency definition into the makefile struct.
 * @param makefile - the makefile to add the dependency to
 * @param tokens - tokenised line: target first, deps from the third token on
 * @param lineNum - line number in the file for ordering
 * @return updated makefile with dependency added
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
UQmakefile store_dependency(
        UQmakefile makefile, const TokenList* tokens, int lineNum)
{
    Dependency dep = {.fileOrder = lineNum};
    dep.target = copy_text_or_exit(tokens->items[0], strlen(tokens->items[0]));
    token_list_append_from(&dep.deps, tokens, 2);
    makefile.deps = resize_or_exit(
            makefile.deps, (makefile.numDeps + 1) * sizeof(Dependency));
    makefile.deps[makefile.numDeps++] = dep;
    return makefile;
}

/**
 * Store a valid phony target definition into the makefile struct.
 * @param makefile - the makefile to add the phony target to
 * @param tokens - tokenised line: name first, pipeline from the third token on
 * @param lineNum - line number in the file for ordering
 * @return updated makefile with phony target added
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
UQmakefile store_phony(
        UQmakefile makefile, const TokenList* tokens, int lineNum)
{
    PhonyTarget phony = {.fileOrder = lineNum};
    phony.name = copy_text_or_exit(tokens->items[0], strlen(tokens->items[0]));
    token_list_append_from(&phony.pipeline, tokens, 2);
    makefile.phonies = resize_or_exit(
            makefile.phonies, (makefile.numPhonies + 1) * sizeof(PhonyTarget));
    makefile.phonies[makefile.numPhonies++] = phony;
    return makefile;
}

/**
 * Process a single tokenised line from the uqmakefile, validating and
 * storing it if valid, printing an error if not.
 * @param makefile - current makefile state to update
 * @param tokens - tokenised line, at least two tokens
 * @param filename - uqmakefile name for error messages
 * @param lineNum - current line number for error messages and ordering
 * @param anyErrors - pointer to error flag, set to true if line is invalid
 * @return updated makefile
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
UQmakefile process_line(UQmakefile makefile, const TokenList* tokens,
        const char* filename, int lineNum, bool* anyErrors)
{
    const char* name = tokens->items[0];
    const char* separator = tokens->items[1];

    if (strcmp(separator, "=") == 0) {
        // Variable definition line
        if (!is_variable_definition(tokens)) {
            fprintf(stderr, "%s: line %d: variable definition invalid\n",
                    filename, lineNum);
            *anyErrors = true;
        } else {
            makefile = store_variable(makefile, tokens, lineNum);
        }
    } else if (strcmp(separator, ":") == 0) {
        // Dependency definition line
        if (!is_dependency_definition(tokens)) {
            fprintf(stderr, "%s: line %d: dependency definition invalid\n",
                    filename, lineNum);
            *anyErrors = true;
        } else if (is_duplicate_target(makefile, name)) {
            fprintf(stderr,
                    "%s: line %d: target name found more than"
                    " once\n",
                    filename, lineNum);
            *anyErrors = true;
        } else {
            makefile = store_dependency(makefile, tokens, lineNum);
        }
    } else if (strcmp(separator, "~") == 0) {
        // Phony target definition line
        if (!is_phony_definition(tokens)) {
            fprintf(stderr,
                    "%s: line %d: invalid phony target"
                    " definition\n",
                    filename, lineNum);
            *anyErrors = true;
        } else if (is_duplicate_target(makefile, name)) {
            fprintf(stderr,
                    "%s: line %d: target name found more than"
                    " once\n",
                    filename, lineNum);
            *anyErrors = true;
        } else {
            makefile = store_phony(makefile, tokens, lineNum);
        }
    } else {
        // Second token is not =, : or ~ - line type unknown
        fprintf(stderr, "%s: line %d: line not valid\n", filename, lineNum);
        *anyErrors = true;
    }
    return makefile;
}

/**
 * Parse and validate the uqmakefile, storing all valid lines.
 * Prints errors for all invalid lines then exits with status 5 if any
 * are found, or status 9 if no targets are defined.
 * @param file - open FILE* for the uqmakefile
 * @param filename - name of the uqmakefile (for error messages)
 * @return populated UQmakefile struct
 * @error Exits with status 4 if the file cannot be read
 * @error Exits with status 5 if any invalid lines found
 * @error Exits with status 9 if no dependency or phony targets found
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
UQmakefile parse_makefile(FILE* file, const char* filename)
{
    UQmakefile makefile = emptyUQmakefile;
    char* lineBuffer = NULL;
    size_t bufferLen = 0;
    ssize_t numBytesRead = 0;
    int lineNum = 0;
    bool anyErrors = false;

    while ((numBytesRead = getline(&lineBuffer, &bufferLen, file)) >= 0) {
        lineNum++;
        if (numBytesRead > 0 && lineBuffer[numBytesRead - 1] == '\n') {
            lineBuffer[numBytesRead - 1] = '\0';
        }
        TokenList tokens = tokenise_line(lineBuffer);

        // Skip blank and comment lines
        if (tokens.count == 0 || tokens.items[0][0] == '#') {
            token_list_free(&tokens);
            continue;
        }
        if (tokens.count < 2) {
            fprintf(stderr, "%s: line %d: line not valid\n", filename, lineNum);
            anyErrors = true;
            token_list_free(&tokens);
            continue;
        }
        makefile = process_line(
                makefile, &tokens, filename, lineNum, &anyErrors);
        token_list_free(&tokens);
    }
    free(lineBuffer);

    // getline() also stops on a read error, for example on a directory
    if (ferror(file)) {
        free_uqmakefile(makefile);
        fprintf(stderr, "uqmakelite: unable to read from file \"%s\"\n",
                filename);
        exit(exitFileError);
    }

    if (anyErrors) {
        free_uqmakefile(makefile);
        exit(exitFormatError);
    }
    if (makefile.numDeps == 0 && makefile.numPhonies == 0) {
        free_uqmakefile(makefile);
        fprintf(stderr, "%s: did not find targets in file\n", filename);
        exit(exitNoTargets);
    }
    return makefile;
}

/**
 * Check that all targets given on the command line exist in the
 * uqmakefile. Prints an error for each missing target then exits
 * with status 20 if any are not found.
 * @param params - parsed command line parameters
 * @param makefile - parsed UQmakefile to search
 * @param filename - uqmakefile name (for error messages)
 * @error Exits with status 20 if any target is not found
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
void check_targets_exist(
        Parameters params, UQmakefile makefile, const char* filename)
{
    bool anyMissing = false;

    for (int i = 0; i < params.numTargets; i++) {
        const char* target = params.targets[i];
        bool found = false;

        // Search dependency definitions
        for (size_t j = 0; j < makefile.numDeps; j++) {
            if (strcmp(makefile.deps[j].target, target) == 0) {
                found = true;
                break;
            }
        }

        // Search phony target definitions if not found yet
        if (!found) {
            for (size_t j = 0; j < makefile.numPhonies; j++) {
                if (strcmp(makefile.phonies[j].name, target) == 0) {
                    found = true;
                    break;
                }
            }
        }

        if (!found) {
            fprintf(stderr,
                    "uqmakelite: cannot find target \"%s\" in file"
                    " \"%s\"\n",
                    target, filename);
            anyMissing = true;
        }
    }

    if (anyMissing) {
        free_uqmakefile(makefile);
        exit(exitTargetNotFound);
    }
}

/**
 * Look up a variable's current value by name.
 * @param makefile - the makefile containing variable definitions
 * @param name - variable name to look up
 * @return pointer to the Variable, or NULL if not found
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
Variable* find_variable(UQmakefile* makefile, const char* name)
{
    for (size_t i = 0; i < makefile->numVariables; i++) {
        if (strcmp(makefile->variables[i].name, name) == 0) {
            return &makefile->variables[i];
        }
    }
    return NULL;
}

/**
 * Expand a list of tokens by replacing $varname tokens with their
 * current values. A variable that has no value yet expands to nothing and
 * causes a warning.
 * @param input - the tokens to expand
 * @param makefile - the makefile containing variable definitions
 * @return new expanded list; the caller must free it
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
TokenList expand_tokens(const TokenList* input, UQmakefile* makefile)
{
    TokenList result = {0};

    for (size_t i = 0; i < input->count; i++) {
        const char* token = input->items[i];

        if (token[0] == '$') {
            const char* varName = token + 1;
            const Variable* var = find_variable(makefile, varName);
            if (var != NULL && var->defined) {
                token_list_append_from(&result, &var->value, 0);
            } else {
                fprintf(stderr, "Unknown variable: \"%s\"\n", varName);
            }
        } else {
            // Regular token - add as-is
            token_list_append(&result, token, strlen(token));
        }
    }
    return result;
}

/**
 * Replace a list of tokens by its expanded form.
 * @param tokens - the tokens to expand; the old words are freed
 * @param makefile - the makefile containing variable definitions
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
void expand_in_place(TokenList* tokens, UQmakefile* makefile)
{
    TokenList expanded = expand_tokens(tokens, makefile);
    token_list_free(tokens);
    *tokens = expanded;
}

/**
 * Apply a single variable definition, expanding any $varname references
 * using the current variable values and storing the result.
 * @param makefile - the makefile whose variable array will be updated
 * @param name - variable name to define
 * @param valueTokens - raw value tokens (may contain $varname references)
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
void apply_variable_def(
        UQmakefile* makefile, const char* name, const TokenList* valueTokens)
{
    // Expand the value using current variable state
    TokenList expanded = expand_tokens(valueTokens, makefile);
    Variable* var = find_variable(makefile, name);

    if (var == NULL) {
        // Variable doesn't exist yet - add it
        Variable newVar = {.name = copy_text_or_exit(name, strlen(name))};
        makefile->variables = resize_or_exit(makefile->variables,
                (makefile->numVariables + 1) * sizeof(Variable));
        var = &makefile->variables[makefile->numVariables++];
        *var = newVar;
    }
    token_list_free(&var->value);
    var->value = expanded;
    var->defined = true;
}

/**
 * Apply all variable definitions from the uqmakefile in file order,
 * expanding $varname references against currently defined variables.
 * @param makefile - the makefile whose variables will be processed
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
void apply_file_variables(UQmakefile* makefile)
{
    // Find the maximum fileOrder to know the range to iterate
    int maxOrder = 0;
    for (size_t i = 0; i < makefile->numVariables; i++) {
        if (makefile->variables[i].fileOrder > maxOrder) {
            maxOrder = makefile->variables[i].fileOrder;
        }
    }

    // Process each variable in file order using raw unexpanded tokens
    for (int order = 1; order <= maxOrder; order++) {
        for (size_t i = 0; i < makefile->numVariables; i++) {
            if (makefile->variables[i].fileOrder == order) {
                apply_variable_def(makefile, makefile->variables[i].name,
                        &makefile->variables[i].rawValue);
                break;
            }
        }
    }
}

/**
 * Determine final values of all variables by applying defaults,
 * then uqmakefile definitions, then command line definitions in order.
 * @param makefile - parsed UQmakefile containing variable definitions
 * @param params - parsed command line parameters with var=value args
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
void determine_variables(UQmakefile* makefile, Parameters params)
{
    // Step 1: set default variable values
    const char* defaultNames[]
            = {"COMPILER", "LINKER", "COMPILEFLAGS", "LINKFLAGS"};
    const char* defaultValues[] = {"gcc", "gcc", "-Wall -Wextra -pedantic", ""};

    for (int i = 0; i < numDefaultVars; i++) {
        TokenList val = tokenise_line(defaultValues[i]);
        apply_variable_def(makefile, defaultNames[i], &val);
        token_list_free(&val);
    }

    // Step 2: apply variable definitions from the uqmakefile in file order
    apply_file_variables(makefile);

    // Step 3: apply command line variable definitions in order
    for (int i = 0; i < params.numVarDefs; i++) {
        // The name comes first, then "=", then the value
        TokenList tokens = tokenise_line(params.varDefs[i]);
        TokenList val = {0};
        token_list_append_from(&val, &tokens, 2);
        apply_variable_def(makefile, tokens.items[0], &val);
        token_list_free(&val);
        token_list_free(&tokens);
    }
}

/**
 * Find a dependency definition by target name.
 * @param makefile - the makefile to search
 * @param target - target name to find
 * @return pointer to the Dependency, or NULL if not found
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
Dependency* find_dependency(UQmakefile* makefile, const char* target)
{
    for (size_t i = 0; i < makefile->numDeps; i++) {
        if (strcmp(makefile->deps[i].target, target) == 0) {
            return &makefile->deps[i];
        }
    }
    return NULL;
}

/**
 * Find a phony target definition by name.
 * @param makefile - the makefile to search
 * @param name - phony target name to find
 * @return pointer to the PhonyTarget, or NULL if not found
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
PhonyTarget* find_phony(UQmakefile* makefile, const char* name)
{
    for (size_t i = 0; i < makefile->numPhonies; i++) {
        if (strcmp(makefile->phonies[i].name, name) == 0) {
            return &makefile->phonies[i];
        }
    }
    return NULL;
}

/**
 * Get the modification time of a file in nanoseconds since epoch.
 * @param filename - path to the file
 * @param exists - set to true if file exists, false otherwise
 * @return modification time as struct timespec, or zero if file not found
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
struct timespec get_mod_time(const char* filename, bool* exists)
{
    struct stat st;
    struct timespec zero = {0, 0};
    if (stat(filename, &st) != 0) {
        *exists = false;
        return zero;
    }
    *exists = true;
    return st.st_mtim;
}

/**
 * Compare two timespec values.
 * @param a,b - the two times to compare
 * @return true if a is newer than b (later modification time)
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
bool is_newer(struct timespec a, struct timespec b)
{
    if (a.tv_sec != b.tv_sec) {
        return a.tv_sec > b.tv_sec;
    }
    return a.tv_nsec > b.tv_nsec;
}

/**
 * Expand a command and print it as a space-separated command line.
 * Returns a newly allocated array of strings for use with execvp.
 * @param command - raw tokens to expand and print
 * @param makefile - makefile containing variable definitions
 * @return newly allocated array of expanded argument strings
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
char** expand_and_build_args(const TokenList* command, UQmakefile* makefile)
{
    TokenList expanded = expand_tokens(command, makefile);
    char** args = resize_or_exit(NULL, (expanded.count + 1) * sizeof(char*));
    for (size_t i = 0; i < expanded.count; i++) {
        args[i] = copy_text_or_exit(
                expanded.items[i], strlen(expanded.items[i]));
        if (i > 0) {
            printf(" ");
        }
        printf("%s", expanded.items[i]);
    }
    printf("\n");
    args[expanded.count] = NULL;
    token_list_free(&expanded);
    return args;
}

/**
 * SIGINT signal handler - sets the interrupted flag.
 * @param sig - signal number (unused)
 * @global interrupted - sets to 1 when SIGINT received
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
void handle_sigint(int sig __attribute__((unused)))
{
    interrupted = 1;
}

/**
 * Set up the SIGINT signal handler using sigaction. SIGCHLD gets its default
 * action, because children cannot be waited for if the caller ignored it.
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
void setup_signal_handler(void)
{
    struct sigaction sa;
    sa.sa_handler = handle_sigint;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, NULL);
    signal(SIGCHLD, SIG_DFL);
}

/**
 * Print a message and exit if SIGINT was received.
 * @global interrupted - read only
 * @error Exits with status 13 if the program was interrupted
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
void exit_if_interrupted(void)
{
    if (interrupted) {
        fprintf(stderr, "uqmakelite: execution interrupted by signal\n");
        exit(exitInterrupted);
    }
}

/**
 * Block SIGINT and SIGCHLD, so that they stay pending until
 * wait_for_children() fetches them. Without this, a signal that arrives just
 * before the program starts to wait would be missed.
 * @param oldMask - filled with the signals that were blocked before
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
void block_child_signals(sigset_t* oldMask)
{
    sigset_t signals;
    sigemptyset(&signals);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGCHLD);
    sigprocmask(SIG_BLOCK, &signals, oldMask);
}

/**
 * Replace this child process by a program.
 * @param args - null-terminated array of command arguments
 * @param oldMask - signals that must be blocked in the program
 * @error Exits with status 98 if the program cannot be executed
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
void execute_program(char** args, const sigset_t* oldMask)
{
    // Without this, a SIGINT that is pending now would only set the flag
    signal(SIGINT, SIG_DFL);
    sigprocmask(SIG_SETMASK, oldMask, NULL);
    execvp(args[0], args);
    // Not exit(): that could write the output buffered by the parent again
    _exit(exitExecFailed);
}

/**
 * Send a signal to all children that were not reaped yet.
 * @param pids - process IDs, 0 for a child that was reaped
 * @param numPids - number of process IDs
 * @param sig - signal to send
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
void signal_children(const pid_t* pids, int numPids, int sig)
{
    for (int i = 0; i < numPids; i++) {
        if (pids[i] > 0) {
            kill(pids[i], sig);
        }
    }
}

/**
 * Reap children that have terminated.
 * @param pids - process IDs; those of reaped children are set to 0
 * @param statuses - filled with the wait status of each reaped child
 * @param numPids - number of process IDs
 * @param options - 0 to wait for all children, WNOHANG to return at once
 * @return the number of children reaped by this call
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
int reap_children(pid_t* pids, int* statuses, int numPids, int options)
{
    int numReaped = 0;
    for (int i = 0; i < numPids; i++) {
        if (pids[i] == 0) {
            continue;
        }
        pid_t result = waitpid(pids[i], &statuses[i], options);
        if (result != 0) {
            pids[i] = 0;
            numReaped++;
        }
        if (result < 0) {
            statuses[i] = -1; // Counts as a child that did not exit normally
        }
    }
    return numReaped;
}

/**
 * Get the time that is left until one second after a moment.
 * @param start - the moment, from CLOCK_MONOTONIC
 * @return the time left, or zero if the second is over
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
struct timespec time_left(struct timespec start)
{
    struct timespec now;
    struct timespec left = {0, 0};
    clock_gettime(CLOCK_MONOTONIC, &now);
    long long nanos = (start.tv_sec + waitOneSec - now.tv_sec)
                    * (long long)nanosPerSecond
            + start.tv_nsec - now.tv_nsec;
    if (nanos > 0) {
        left.tv_sec = nanos / nanosPerSecond;
        left.tv_nsec = nanos % nanosPerSecond;
    }
    return left;
}

/**
 * Wait until all children have terminated. After a SIGINT the children get
 * SIGINT as well. When none of them terminates for one second after that, the
 * rest get SIGKILL. The caller must have called block_child_signals() before it
 * started the children.
 * @param pids - process IDs; all are set to 0
 * @param statuses - filled with the wait status of each child
 * @param numPids - number of process IDs
 * @global interrupted - sets to 1 when SIGINT received
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
void wait_for_children(pid_t* pids, int* statuses, int numPids)
{
    sigset_t signals;
    sigemptyset(&signals);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGCHLD);

    struct timespec lastChange = {0, 0};
    bool childrenTold = false; // true once the children got SIGINT
    int numRunning = numPids;
    while (true) {
        int numReaped = reap_children(pids, statuses, numPids, WNOHANG);
        numRunning -= numReaped;
        if (numRunning == 0) {
            return;
        }
        if (!interrupted) {
            if (sigwaitinfo(&signals, NULL) != SIGINT) {
                continue; // a child has changed, so reap again
            }
            interrupted = 1;
        }
        if (!childrenTold) {
            childrenTold = true;
            signal_children(pids, numPids, SIGINT);
            clock_gettime(CLOCK_MONOTONIC, &lastChange);
            continue;
        }

        if (numReaped > 0) {
            clock_gettime(CLOCK_MONOTONIC, &lastChange);
        }
        struct timespec timeout = time_left(lastChange);
        if (sigtimedwait(&signals, NULL, &timeout) < 0 && errno == EAGAIN) {
            signal_children(pids, numPids, SIGKILL);
            reap_children(pids, statuses, numPids, 0);
            return;
        }
    }
}

/**
 * Run a command given as a null-terminated argv array.
 * Prints error and exits if command fails.
 * Checks interrupted flag before running.
 * @param args - null-terminated array of command arguments
 * @param target - target name for error messages
 * @error Exits with the status of the command if it fails, 98 if it cannot be
 * executed, 99 if a signal ended it, 13 if this program was interrupted
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
void run_command(char** args, const char* target)
{
    exit_if_interrupted();
    // Print the command before its output, also when stdout is a file
    fflush(stdout);

    sigset_t oldMask;
    block_child_signals(&oldMask);
    pid_t pid = fork();
    if (pid == 0) {
        execute_program(args, &oldMask);
    }

    int status = 0;
    bool started = pid > 0;
    if (started) {
        wait_for_children(&pid, &status, 1);
    }
    sigprocmask(SIG_SETMASK, &oldMask, NULL);
    exit_if_interrupted();

    if (started && WIFEXITED(status) && WEXITSTATUS(status) == 0) {
        return;
    }
    fprintf(stderr,
            "uqmakelite: unable to build target \"%s\""
            " - aborting\n",
            target);
    if (!started) {
        exit(exitExecFailed);
    }
    exit(WIFEXITED(status) ? WEXITSTATUS(status) : exitSignalled);
}

/**
 * Free a null-terminated array of strings.
 * @param args - the array to free
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
void free_args(char** args)
{
    for (int i = 0; args[i]; i++) {
        free(args[i]);
    }
    free(args);
}

/**
 * Check if target needs rebuilding based on timestamps of dependencies.
 * @param target - target filename
 * @param dep - the dependency definition for this target
 * @param anyDepBuilt - true if any dependency was just built
 * @param makefile - the makefile (for phony target lookup)
 * @return true if target needs to be rebuilt
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
bool needs_rebuild(const char* target, Dependency* dep, bool anyDepBuilt,
        UQmakefile* makefile)
{
    bool targetExists;
    struct timespec targetTime = get_mod_time(target, &targetExists);

    if (!targetExists || anyDepBuilt) {
        return true;
    }

    // Check if any dependency file is newer than target
    for (size_t i = 0; i < dep->deps.count; i++) {
        // Phony deps always trigger rebuild
        if (find_phony(makefile, dep->deps.items[i]) != NULL) {
            return true;
        }
        bool depExists;
        struct timespec depTime = get_mod_time(dep->deps.items[i], &depExists);
        if (depExists && is_newer(depTime, targetTime)) {
            return true;
        }
    }
    return false;
}

/**
 * Build command args for compiling a .o file and execute or print it.
 * @param target - the .o target filename
 * @param makefile - the makefile for variable expansion
 * @param test - if true, print only without executing
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
void build_object(const char* target, UQmakefile* makefile, bool test)
{
    // Replace .o with .c to get source file name
    char srcFile[strlen(target) + 1];
    strcpy(srcFile, target);
    srcFile[strlen(target) - 1] = 'c';

    // Build: $COMPILER -c $COMPILEFLAGS srcFile
    TokenList cmd = tokenise_line("$COMPILER -c $COMPILEFLAGS");
    token_list_append(&cmd, srcFile, strlen(srcFile));
    char** args = expand_and_build_args(&cmd, makefile);
    token_list_free(&cmd);
    if (!test) {
        run_command(args, target);
    }
    free_args(args);
}

/**
 * Build command args for linking an executable and execute or print it.
 * @param target - the executable target filename
 * @param dep - the dependency definition (provides list of object files)
 * @param makefile - the makefile for variable expansion
 * @param test - if true, print only without executing
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
void build_executable(
        const char* target, Dependency* dep, UQmakefile* makefile, bool test)
{
    // Build: $LINKER $COMPILEFLAGS -o target deps $LINKFLAGS
    TokenList cmd = tokenise_line("$LINKER $COMPILEFLAGS -o");
    token_list_append(&cmd, target, strlen(target));
    // Add only non-phony dependencies
    for (size_t i = 0; i < dep->deps.count; i++) {
        const char* name = dep->deps.items[i];
        if (find_phony(makefile, name) == NULL) {
            token_list_append(&cmd, name, strlen(name));
        }
    }
    token_list_append(&cmd, "$LINKFLAGS", strlen("$LINKFLAGS"));
    char** args = expand_and_build_args(&cmd, makefile);
    token_list_free(&cmd);
    if (!test) {
        run_command(args, target);
    }
    free_args(args);
}

/**
 * Split a flat pipeline into individual commands at => separators.
 * @param pipeline - flat token list including => separators
 * @param numCommands - set to the number of commands found
 * @return array of token lists, one per command (caller must free each)
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
TokenList* split_pipeline(const TokenList* pipeline, int* numCommands)
{
    // Count commands (number of => separators + 1)
    *numCommands = 1;
    for (size_t i = 0; i < pipeline->count; i++) {
        if (strcmp(pipeline->items[i], "=>") == 0) {
            (*numCommands)++;
        }
    }

    TokenList* commands
            = resize_or_exit(NULL, (size_t)*numCommands * sizeof(TokenList));
    int cmdIdx = 0;
    commands[0] = (TokenList) {0};

    // Split on => separators
    for (size_t i = 0; i < pipeline->count; i++) {
        const char* token = pipeline->items[i];
        if (strcmp(token, "=>") == 0) {
            cmdIdx++;
            commands[cmdIdx] = (TokenList) {0};
        } else {
            token_list_append(&commands[cmdIdx], token, strlen(token));
        }
    }
    return commands;
}

/**
 * Validate a pipeline - check each command has at least one argument.
 * @param commands - array of commands
 * @param numCommands - number of commands
 * @return true if pipeline is valid, false otherwise
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
bool validate_pipeline(const TokenList* commands, int numCommands)
{
    if (numCommands == 0) {
        return false;
    }
    for (int i = 0; i < numCommands; i++) {
        if (commands[i].count == 0) {
            return false;
        }
    }
    return true;
}

/**
 * Free an array of commands.
 * @param commands - array of commands to free
 * @param numCommands - number of commands
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
void free_commands(TokenList* commands, int numCommands)
{
    for (int i = 0; i < numCommands; i++) {
        token_list_free(&commands[i]);
    }
    free(commands);
}

/**
 * Execute a single command in a pipeline as a child process.
 * Sets up stdin/stdout using provided file descriptors.
 * @param args - null-terminated argument array for the command
 * @param stdinFd - file descriptor to use as stdin (-1 for /dev/null)
 * @param stdoutFd - file descriptor to use as stdout (-1 for inherited)
 * @param oldMask - signals that must be blocked in the command
 * @return pid of the child process, or -1 if it could not be created
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
pid_t exec_pipeline_cmd(
        char** args, int stdinFd, int stdoutFd, const sigset_t* oldMask)
{
    pid_t pid = fork();
    if (pid != 0) {
        return pid; // parent returns child pid
    }

    // The pipe ends close themselves on exec. Their copies on stdin and stdout
    // stay open, and so do the files that the caller of uqmakelite passed on.
    if (stdinFd < 0) {
        // First command reads from /dev/null
        stdinFd = open("/dev/null", O_RDONLY | O_CLOEXEC);
    }
    if (dup2(stdinFd, STDIN_FILENO) < 0
            || (stdoutFd >= 0 && dup2(stdoutFd, STDOUT_FILENO) < 0)) {
        _exit(exitExecFailed);
    }
    execute_program(args, oldMask);
    return -1; // not reached
}

/**
 * Start all commands of a pipeline.
 * @param commands - array of commands
 * @param numCommands - number of commands
 * @param pids - filled with the process IDs of the started commands
 * @param oldMask - signals that must be blocked in the commands
 * @return the number of commands started, less than numCommands on an error
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
int start_pipeline(const TokenList* commands, int numCommands, pid_t* pids,
        const sigset_t* oldMask)
{
    int numStarted = 0;
    int prevReadFd = -1; // read end of previous pipe

    for (int i = 0; i < numCommands; i++) {
        // Create pipe for all but the last command
        int pipeFds[2] = {-1, -1};
        if (i < numCommands - 1 && pipe2(pipeFds, O_CLOEXEC) < 0) {
            break;
        }

        // Build null-terminated args array
        size_t numArgs = commands[i].count;
        char** args = resize_or_exit(NULL, (numArgs + 1) * sizeof(char*));
        memcpy(args, commands[i].items, numArgs * sizeof(char*));
        args[numArgs] = NULL;
        pids[i] = exec_pipeline_cmd(args, prevReadFd, pipeFds[1], oldMask);
        free(args);

        // Close file descriptors in parent after fork
        if (prevReadFd >= 0) {
            close(prevReadFd);
        }
        if (pipeFds[1] >= 0) {
            close(pipeFds[1]);
        }
        prevReadFd = pipeFds[0];
        if (pids[i] < 0) {
            break;
        }
        numStarted++;
    }
    if (prevReadFd >= 0) {
        close(prevReadFd);
    }
    return numStarted;
}

/**
 * Check the results of a pipeline. It failed if any command was ended by a
 * signal or could not be executed, or if the last one reported an error.
 * @param statuses - array of wait statuses
 * @param numCommands - number of commands
 * @return true if the pipeline failed
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
bool pipeline_failed(const int* statuses, int numCommands)
{
    for (int i = 0; i < numCommands; i++) {
        if (!WIFEXITED(statuses[i])
                || WEXITSTATUS(statuses[i]) == exitExecFailed) {
            return true;
        }
    }
    return WEXITSTATUS(statuses[numCommands - 1]) != 0;
}

/**
 * Execute a command pipeline, connecting commands with pipes.
 * Waits for all children and exits on pipeline error or interruption.
 * @param commands - array of commands
 * @param numCommands - number of commands
 * @error Exits with status 16 if the pipeline fails, or 13 if this program was
 * interrupted
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
void execute_pipeline(const TokenList* commands, int numCommands)
{
    exit_if_interrupted();
    fflush(stdout);

    pid_t* pids = resize_or_exit(NULL, (size_t)numCommands * sizeof(pid_t));
    int* statuses = resize_or_exit(NULL, (size_t)numCommands * sizeof(int));

    sigset_t oldMask;
    block_child_signals(&oldMask);
    int numStarted = start_pipeline(commands, numCommands, pids, &oldMask);
    if (numStarted < numCommands) {
        // An incomplete pipeline has no use
        signal_children(pids, numStarted, SIGKILL);
    }
    wait_for_children(pids, statuses, numStarted);
    sigprocmask(SIG_SETMASK, &oldMask, NULL);

    bool failed = numStarted < numCommands
            || pipeline_failed(statuses, numCommands);
    free(pids);
    free(statuses);

    exit_if_interrupted();
    if (failed) {
        fprintf(stderr, "uqmakelite: command pipeline error\n");
        exit(exitPipelineError);
    }
}

/**
 * Handle building a phony target - expand, print and optionally execute
 * its command pipeline.
 * @param phony - the phony target to build
 * @param makefile - the makefile for variable expansion
 * @param test - if true, print only without executing
 * @return always true since phony targets always trigger a rebuild
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
bool build_phony_target(PhonyTarget* phony, UQmakefile* makefile, bool test)
{
    if (!phony->expanded) {
        expand_in_place(&phony->pipeline, makefile);
        phony->expanded = true;
    }

    // Split pipeline into commands at => separators
    int numCommands;
    TokenList* commands = split_pipeline(&phony->pipeline, &numCommands);

    // Validate pipeline before printing or executing
    if (!validate_pipeline(commands, numCommands)) {
        free_commands(commands, numCommands);
        fprintf(stderr, "uqmakelite: command pipeline invalid\n");
        exit(exitPipelineInvalid);
    }

    // Print the pipeline with spaces around =>
    for (size_t i = 0; i < phony->pipeline.count; i++) {
        if (i > 0) {
            printf(" ");
        }
        printf("%s", phony->pipeline.items[i]);
    }
    printf("\n");

    if (!test) {
        execute_pipeline(commands, numCommands);
    }
    free_commands(commands, numCommands);
    return true;
}

/**
 * Check whether a target is an object file, by its name.
 * @param target - the target name
 * @return true if the name ends with .o
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
bool is_object_file(const char* target)
{
    size_t length = strlen(target);
    return length > 2 && strcmp(target + length - 2, ".o") == 0;
}

/**
 * Resolve the dependency for a target. An object file without dependencies,
 * with or without a line in the file, depends on the matching .c file.
 * @param target - the target name
 * @param makefile - the makefile to search
 * @param syntheticDep - caller-provided Dependency struct to fill if needed
 * @return pointer to resolved Dependency, or NULL if the target has no
 * dependencies
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
Dependency* resolve_dependency(
        const char* target, UQmakefile* makefile, Dependency* syntheticDep)
{
    Dependency* dep = find_dependency(makefile, target);

    if (dep != NULL) {
        if (!dep->expanded) {
            expand_in_place(&dep->deps, makefile);
            dep->expanded = true;
        }
        if (dep->deps.count > 0) {
            return dep;
        }
    }
    if (!is_object_file(target)) {
        return NULL;
    }

    if (dep == NULL) {
        *syntheticDep = (Dependency) {.expanded = true};
        dep = syntheticDep;
    }
    char* sourceFile = copy_text_or_exit(target, strlen(target));
    sourceFile[strlen(target) - 1] = 'c';
    token_list_append(&dep->deps, sourceFile, strlen(sourceFile));
    free(sourceFile);
    return dep;
}

/**
 * Check a file dependency exists, exiting if not found and not in test mode.
 * @param target - the dependency filename to check
 * @return false always (file deps never trigger a rebuild themselves)
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
bool check_file_dep(const char* target)
{
    bool exists;
    get_mod_time(target, &exists);
    if (!exists) {
        fprintf(stderr,
                "uqmakelite: \"%s\" file not found"
                " - aborting\n",
                target);
        exit(exitFileNotFound);
    }
    return false;
}

/**
 * Recursively build all dependencies of a target and return whether
 * any of them were rebuilt.
 * @param dep - the dependency definition whose deps will be built
 * @param makefile - the makefile
 * @param params - command line parameters
 * @return true if any dependency was rebuilt
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
bool build_dependencies(
        Dependency* dep, UQmakefile* makefile, Parameters params)
{
    bool anyDepBuilt = false;
    for (size_t i = 0; i < dep->deps.count; i++) {
        if (build_target(dep->deps.items[i], makefile, params)) {
            anyDepBuilt = true;
        }
    }
    return anyDepBuilt;
}

/**
 * Build the given target, recursively building dependencies first.
 * @param target - name of the target to build
 * @param makefile - parsed UQmakefile
 * @param params - parsed command line parameters
 * @return true if any commands were run to build this target
 * @error Exits with status 5 if the target depends on itself
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
bool build_target(const char* target, UQmakefile* makefile, Parameters params)
{
    // Check if this is a phony target
    PhonyTarget* phony = find_phony(makefile, target);
    if (phony != NULL) {
        return build_phony_target(phony, makefile, params.test);
    }

    // Resolve dependency (handles implicit .o -> .c rule)
    Dependency syntheticDep = {0};
    Dependency* dep = resolve_dependency(target, makefile, &syntheticDep);

    // If no dependency and not .o - must be an existing file
    if (dep == NULL) {
        return check_file_dep(target);
    }
    if (dep->building) {
        fprintf(stderr,
                "uqmakelite: target \"%s\" depends on itself - aborting\n",
                target);
        exit(exitFormatError);
    }

    // Build dependencies then check if this target needs rebuilding
    dep->building = true;
    bool anyDepBuilt = build_dependencies(dep, makefile, params);
    dep->building = false;
    bool rebuild = needs_rebuild(target, dep, anyDepBuilt, makefile);

    // Compile .o or link executable
    if (rebuild && is_object_file(target)) {
        build_object(target, makefile, params.test);
    } else if (rebuild) {
        build_executable(target, dep, makefile, params.test);
    }
    token_list_free(&syntheticDep.deps);
    return rebuild;
}

/**
 * Build all targets specified on the command line, or the default
 * first target if none were specified.
 * @param params - parsed command line parameters
 * @param makefile - parsed and variable-expanded UQmakefile
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
void build_all_targets(Parameters params, UQmakefile* makefile)
{
    if (params.numTargets == 0) {
        // Find and build the first target in file order
        const char* defaultTarget = NULL;
        int firstOrder = -1;
        for (size_t i = 0; i < makefile->numDeps; i++) {
            if (firstOrder < 0 || makefile->deps[i].fileOrder < firstOrder) {
                firstOrder = makefile->deps[i].fileOrder;
                defaultTarget = makefile->deps[i].target;
            }
        }
        for (size_t i = 0; i < makefile->numPhonies; i++) {
            if (firstOrder < 0 || makefile->phonies[i].fileOrder < firstOrder) {
                firstOrder = makefile->phonies[i].fileOrder;
                defaultTarget = makefile->phonies[i].name;
            }
        }
        if (defaultTarget != NULL) {
            bool built = build_target(defaultTarget, makefile, params);
            if (!built) {
                printf("Target \"%s\" up to date\n", defaultTarget);
            }
        }
        return;
    }

    // Build each target specified on the command line
    for (int i = 0; i < params.numTargets; i++) {
        bool built = build_target(params.targets[i], makefile, params);
        if (!built) {
            printf("Target \"%s\" up to date\n", params.targets[i]);
        }
    }
}

/**
 * Make sure that stdin, stdout and stderr are open, so that a pipe never gets
 * one of their numbers.
 * @ai Wrote Code
 * @ai Wrote Comments
 * @aitool Claude
 * @aidetails Claude wrote this function
 */
void open_standard_files(void)
{
    int fd = open("/dev/null", O_RDWR);
    while (fd >= 0 && fd <= STDERR_FILENO) {
        fd = open("/dev/null", O_RDWR);
    }
    if (fd >= 0) {
        close(fd);
    }
}

/**
 * Entry point for uqmakelite. Parses arguments, reads and validates
 * the uqmakefile, determines variable values, and builds targets.
 * @param argc - number of command line arguments
 * @param argv - null-terminated array of command line argument strings
 * @return 0 on success, non-zero on error
 * @ai Wrote Code
 * @aidetails Claude wrote this function
 */
int main(int argc, char* argv[])
{
    open_standard_files();

    // Step 1: parse and validate command line arguments
    Parameters params = parse_command_line(argc, argv);

    // Step 2: check uqmakefile can be opened
    FILE* makefileStream = open_makefile(params.makefileName);

    // Step 3: check command line var=value definitions
    check_cmdline_vars(params);

    // Step 4: parse and validate the uqmakefile
    UQmakefile makefile = parse_makefile(makefileStream, params.makefileName);
    fclose(makefileStream);

    // Step 5: check requested targets exist in the file
    check_targets_exist(params, makefile, params.makefileName);

    // Step 6: determine final variable values
    determine_variables(&makefile, params);

    // Set up SIGINT handler before building targets
    setup_signal_handler();

    // Step 7: build each target (or default if none specified)
    build_all_targets(params, &makefile);

    // Step 8: free memory and exit
    free(params.varDefs);
    free(params.targets);
    free_uqmakefile(makefile);
    return 0;
}
