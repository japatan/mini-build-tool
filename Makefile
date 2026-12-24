CC ?= gcc
CFLAGS ?= -g -O1
ALL_CFLAGS = -std=gnu99 -Wall -Wextra -pedantic $(CFLAGS)

PROG = uqmakelite
SRCS = uqmakelite.c uqmakefile.c tokeniser.c tokenlist.c memory.c
OBJS = $(SRCS:.c=.o)
DEPS = $(SRCS:.c=.d)

.PHONY: all debug coverage test clean
.DEFAULT_GOAL := all

all: $(PROG)

$(PROG): $(OBJS)
	$(CC) $(ALL_CFLAGS) -o $@ $(OBJS) $(LDFLAGS)

# -MMD writes the header files that each source file uses to a .d file
%.o: %.c
	$(CC) $(ALL_CFLAGS) $(CPPFLAGS) -MMD -c -o $@ $<

debug:
	$(MAKE) clean
	$(MAKE) CFLAGS="-g -O0"

coverage:
	$(MAKE) clean
	$(MAKE) CFLAGS="-g -O0 --coverage"

test: $(PROG)
	bash tests/run_tests.sh

clean:
	rm -f $(PROG) $(OBJS) $(DEPS) *.gcov *.gcda *.gcno

-include $(DEPS)
