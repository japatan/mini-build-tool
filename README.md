# Mini build tool

A small build tool in C, similar to `make`: it compares file times and runs only the commands that are needed. The program is called `uqmakelite`.

**Contents**

- [Quick start](#quick-start)
- [The UQmakefile](#the-uqmakefile)
- [Command line](#command-line)
- [How it works](#how-it-works)
- [Tests](#tests)
- [Background and use of AI](#background-and-use-of-ai)

## Quick start

You need Linux (or WSL on Windows), `gcc` and `make`. The [example project](example) shows the main features:

```console
$ make
$ cd example
$ ../uqmakelite
gcc -c -std=gnu99 -Wall -Wextra main.c
gcc -c -std=gnu99 -Wall -Wextra greeting.c
gcc -std=gnu99 -Wall -Wextra -o greet main.o greeting.o
$ ../uqmakelite
Target "greet" up to date
$ touch greeting.c
$ ../uqmakelite
gcc -c -std=gnu99 -Wall -Wextra greeting.c
gcc -std=gnu99 -Wall -Wextra -o greet main.o greeting.o
$ ../uqmakelite count
cat main.c greeting.c greeting.h => wc -l
41
```

## The UQmakefile

```text
COMPILEFLAGS = -std=gnu99 -Wall
OBJECTS = main.o greeting.o

greet : $OBJECTS
main.o : main.c greeting.h
greeting.o : greeting.c greeting.h

count ~ cat main.c greeting.c => wc -l
```

- `NAME = value` sets a variable, and `$NAME` uses it.
- `target : files` says what a program or `.o` file is made from. The tool knows the compile and link commands.
- `COMPILER`, `COMPILEFLAGS`, `LINKER` and `LINKFLAGS` change these commands.
- `name ~ command` gives a command its own name. `=>` connects commands with pipes, like `|` in a shell.

## Command line

```text
uqmakelite [--test] [--uqmakefile filename] [var=value]... [target]...
```

- `--test` shows the commands without running them.
- `--uqmakefile filename` reads another file instead of `UQmakefile`.
- `var=value` replaces a variable from the file.
- Without a target, the first one in the file is built.

## How it works

- **Processes:** it starts every command itself with `fork` and `exec`, without a shell. The commands of a pipeline run at the same time.
- **Failures:** when a command or any part of a pipeline fails, the build stops with an error.
- **Ctrl+C:** running commands are asked to stop. After one second, those that ignore it are killed.
- **Loops:** a target that depends on itself is reported, also through other targets.

| File | Job |
| --- | --- |
| `uqmakelite.c` | Command line, build decisions, processes and signals |
| `uqmakefile.c` | Data structures for the rules |
| `tokeniser.c`, `tokenlist.c` | Split and check the lines of a UQmakefile |
| `memory.c` | Memory allocation with error checks |

## Tests

`make test` runs 50 checks: rebuild rules, variables, pipelines, Ctrl+C, failed commands, dependency loops and invalid files. They pass on Ubuntu with `gcc`.

## Background and use of AI

This project started as an assignment for CSSE2310 at The University of Queensland in Semester 1, 2026. This is not the submitted version: bugs found later are fixed, and the course library is replaced.

The `@ai` tags in the code describe how AI was used in the original coursework. The later clean-up, bug fixes, tests and replacement code were made with Claude.

If you take this course, do your own work: copying from here is academic misconduct.

Related projects: [synonym-finder](https://github.com/japatan/synonym-finder) and [llm-chat-server](https://github.com/japatan/llm-chat-server).
