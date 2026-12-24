#!/bin/bash
# Tests for uqmakelite. Run with "make test".
# To test another build: PROG=/path/to/uqmakelite bash tests/run_tests.sh

cd "$(dirname "$0")/.." || exit 1
prog=$(realpath "${PROG:-./uqmakelite}")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$work" || exit 1
passed=0
failed=0

result() { # result NAME CONDITION_STATUS [DETAIL]
    if [ "$2" -eq 0 ]; then
        passed=$((passed + 1))
    else
        failed=$((failed + 1))
        echo "FAIL: $1"
        [ -n "$3" ] && echo "$3" | sed 's/^/  /'
    fi
}

# check NAME EXPECTED_STATUS EXPECTED_STDOUT EXPECTED_STDERR ARGUMENT...
check() {
    local name="$1" status="$2" out="$3" err="$4" actual
    shift 4
    timeout 20 "$prog" "$@" </dev/null >out.log 2>err.log
    actual=$?
    [ "$actual" -eq "$status" ] && [ "$(cat out.log)" = "$out" ] &&
        [ "$(cat err.log)" = "$err" ]
    result "$name" $? "exit $actual, expected $status
$(cat out.log err.log)"
}

rules() { cat >UQmakefile; }

usage='Usage: uqmakelite [--test] [--uqmakefile filename] [var=value]... [target]...'
flags='-Wall -Wextra -pedantic'
echo 'int main(void) { return 0; }' >main.c
echo 'int number;' >other.c

# --- building ---
rules <<'END'
# a comment
OBJECTS = main.o other.o
app:$OBJECTS
main.o : main.c
show ~ echo b a c => tr a-z A-Z => cat
clean ~ rm -f app $OBJECTS
END
all="gcc -c $flags main.c
gcc -c $flags other.c
gcc $flags -o app main.o other.o"
check "print only" 0 "$all" '' --test
[ ! -e app ]; result "print only builds nothing" $?
check "build" 0 "$all" ''
[ -x app ]; result "build makes the program" $?
check "nothing to do" 0 'Target "app" up to date' ''
touch -d '+2 seconds' other.c
check "changed file" 0 "gcc -c $flags other.c
gcc $flags -o app main.o other.o" '' --test
touch -d '-1 hour' other.c
check "pipeline" 0 'echo b a c => tr a-z A-Z => cat
B A C' '' show
check "two targets" 0 'rm -f app main.o other.o
gcc -c '"$flags"' main.c' '' clean main.o
rm -f main.o
check "variables on the command line" 0 "clang -c -O2 main.c" '' \
    --test COMPILER=clang COMPILEFLAGS=-O2 main.o

# --- variables ---
rules <<'END'
A = $B hi
B = late
C = $C again
E =
t ~ echo $A $B $C $E
bad ~ echo x => $E
END
warn='Unknown variable: "B"
Unknown variable: "C"'
check "a later variable is not known yet" 0 'echo hi late again' "$warn" --test
check "command line comes last" 0 'echo hi now again' "$warn" --test B=now
check "warnings only once for a repeated target" 0 'echo hi late again
echo hi late again' "$warn" --test t t
check "command is empty after expansion" 15 '' "$warn
uqmakelite: command pipeline invalid" bad
rules <<'END'
F = -std=gnu99 a:b c~d
t ~ echo $F $NONE end
END
check "separators inside words" 0 'echo -std=gnu99 a:b c~d end' \
    'Unknown variable: "NONE"' --test

# --- dependencies ---
rules <<'END'
app : setup main.o
main.o :
setup ~ echo s
nothing :
plain.txt : $EMPTY
EMPTY =
END
check "phony dependency is not linked" 0 "echo s
gcc -c $flags main.c
gcc $flags -o app main.o" '' --test
check "object file without dependencies uses its source" 0 \
    "gcc -c $flags main.c" '' --test main.o
check "target without dependencies must exist" 11 '' \
    'uqmakelite: "nothing" file not found - aborting' nothing
touch plain.txt
check "existing file without dependencies" 0 'Target "plain.txt" up to date' '' \
    plain.txt
rules <<'END'
main.o : main.c gone.h
END
check "missing dependency" 11 '' \
    'uqmakelite: "gone.h" file not found - aborting' main.o
rules <<'END'
a : b
b : a
self : self
END
check "dependency loop" 5 '' \
    'uqmakelite: target "a" depends on itself - aborting' a
check "target that depends on itself" 5 '' \
    'uqmakelite: target "self" depends on itself - aborting' self

# --- errors in the input ---
rules <<'END'
one
A = 1
1A = 1
x/y : a
ok : a
ok ~ echo
p ~ echo =>
q ~ a > b
r => s
END
check "every wrong line is reported" 5 '' 'UQmakefile: line 1: line not valid
UQmakefile: line 3: variable definition invalid
UQmakefile: line 4: dependency definition invalid
UQmakefile: line 6: target name found more than once
UQmakefile: line 7: invalid phony target definition
UQmakefile: line 8: invalid phony target definition
UQmakefile: line 9: line not valid'
rules <<<'A = 1'
check "no targets" 9 '' 'UQmakefile: did not find targets in file'
check "missing file" 4 '' 'uqmakelite: unable to read from file "none"' \
    --uqmakefile none
check "directory instead of a file" 4 '' \
    'uqmakelite: unable to read from file "."' --uqmakefile .
rules <<<'app : main.o'
check "wrong variable" 10 '' \
    'uqmakelite: definition of variable not valid: "1A=x"' 1A=x
check "unknown target" 20 '' \
    'uqmakelite: cannot find target "ghost" in file "UQmakefile"' ghost
check "option after a target is a target" 20 '' \
    'uqmakelite: cannot find target "--test" in file "UQmakefile"' app --test
check "repeated option" 1 '' "$usage" --test --test
check "missing file name" 1 '' "$usage" --uqmakefile
check "empty argument" 1 '' "$usage" app ''
check "unknown option" 1 '' "$usage" --help

# --- commands that fail ---
printf '#!/bin/bash\nkill -9 $$\n' >selfkill
printf '#!/bin/bash\nexit 7\n' >seven
printf '#!/bin/bash\necho "from the compiler"\n' >fakecc
printf '#!/bin/bash\ntrap "" INT\nfor i in 1 2 3 4 5 6 7 8; do sleep 1; done\n' \
    >stubborn
chmod +x selfkill seven fakecc stubborn
rules <<'END'
main.o : main.c
first ~ false => echo ok
last ~ echo x => false
killed ~ ./selfkill => echo ok
missing ~ no_such_command_x
stdin ~ cat => wc -c
slow ~ sleep 9 => sleep 9
hard ~ sleep 9 => ./stubborn => cat
END
abort='uqmakelite: unable to build target "main.o" - aborting'
check "compiler fails" 7 "./seven -c $flags main.c" "$abort" COMPILER=./seven
check "compiler is missing" 98 "nocc -c $flags main.c" "$abort" COMPILER=nocc
check "compiler is killed" 99 "./selfkill -c $flags main.c" "$abort" \
    COMPILER=./selfkill
check "command line is printed before the output" 0 "./fakecc -c $flags main.c
from the compiler" '' COMPILER=./fakecc
check "only the last status counts" 0 'false => echo ok
ok' '' first
error='uqmakelite: command pipeline error'
check "last command fails" 16 'echo x => false' "$error" last
check "command is killed" 16 './selfkill => echo ok
ok' "$error" killed
check "command is missing" 16 'no_such_command_x' "$error" missing
check "first command has no input" 0 'cat => wc -c
0' '' stdin <<<'text'

# Files opened by the caller stay open in commands, pipe ends do not
rules <<'END'
files ~ true => ls /proc/self/fd => cat
END
if [ -d /proc/self/fd ]; then
    # ls itself opens one more file, the directory it lists
    exec 7<UQmakefile
    "$prog" files 2>&1 </dev/null | tail -n +2 | grep -vx '[0-2]' >out.log
    exec 7<&-
    [ "$(wc -l <out.log)" -eq 2 ] && grep -qx 7 out.log
    result "open files in commands" $? "$(cat out.log)"
fi

# --- interruption ---
rules <<'END'
main.o : main.c
slow ~ sleep 9 => sleep 9
hard ~ sleep 9 => ./stubborn => cat
END
# interrupt NAME MAX_SECONDS KILL_TARGET ARGUMENT...
# KILL_TARGET: "group" is like Ctrl+C in a terminal, "one" only uqmakelite.
interrupt() {
    local name="$1" limit="$2" target="$3" start pid actual took
    shift 3
    setsid "$prog" "$@" >out.log 2>err.log </dev/null &
    pid=$!
    sleep 0.4
    start=$(date +%s%N)
    if [ "$target" = group ]; then kill -INT -- "-$pid"; else kill -INT "$pid"; fi
    wait "$pid"
    actual=$?
    took=$((($(date +%s%N) - start) / 1000000))
    [ "$actual" -eq 13 ] && [ "$took" -lt $((limit * 1000)) ] &&
        [ "$(cat err.log)" = 'uqmakelite: execution interrupted by signal' ]
    result "$name" $? "exit $actual after $took ms
$(cat err.log)"
}
printf '#!/bin/bash\nexec sleep 9\n' >slowcc
chmod +x slowcc
interrupt "interrupt a compiler" 1 one COMPILER=./slowcc
interrupt "Ctrl+C during a compiler" 1 group COMPILER=./slowcc
interrupt "interrupt a pipeline" 1 one slow
interrupt "Ctrl+C during a pipeline" 1 group slow
interrupt "compiler that ignores the signal" 3 one COMPILER=./stubborn
interrupt "pipeline that ignores the signal" 3 one hard

# --- no more processes (a limit that does not apply to root) ---
if [ "$(id -u)" -ne 0 ]; then
    (ulimit -u 1; exec "$prog" slow) >out.log 2>err.log
    actual=$?
    [ "$actual" -eq 16 ] && [ "$(cat err.log)" = "$error" ]
    result "pipeline cannot start" $? "exit $actual: $(cat err.log)"
    (ulimit -u 1; exec "$prog" main.o) >out.log 2>err.log
    actual=$?
    [ "$actual" -eq 98 ] && [ "$(cat err.log)" = "$abort" ]
    result "compiler cannot start" $? "exit $actual: $(cat err.log)"
fi

echo "uqmakelite: $passed passed, $failed failed"
[ "$failed" -eq 0 ]
