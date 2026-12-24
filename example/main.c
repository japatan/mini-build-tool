/// @file main.c
/// @brief Part of the example project for uqmakelite
/// @ai Wrote Code
/// @ai Wrote Comments
/// @aitool Claude
/// @aidetails Claude wrote this example

#include "greeting.h"

int main(int argc, char** argv)
{
    print_greeting(argc > 1 ? argv[1] : "you");
    return 0;
}
