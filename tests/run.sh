#!/bin/sh
# Every case in tests/cases, compiled and run on this machine.
#
# A case is either a program with a .expected file holding what it prints, or
# a program with a .error file holding text its diagnostic must contain. The
# second kind is how a refusal is tested: a compiler that stops is doing its
# job, and the message it stops with is part of what is being checked.
#
# A case may carry <case>.flags, words added to its compile line.
#
# This suite runs where cxx1 can also assemble and link - it is the host-target
# suite. Assembly for the other two targets is checked by tests/emit.sh, which
# needs no assembler and therefore runs anywhere.
set -e
cd "$(dirname "$0")/.."
CXX1="${CXX1:-./cxx3.exe}"

# Every invocation of the compiler runs under a CPU limit, in a subshell so
# the limit does not outlive it. A parser that loops on bad input is a real
# failure mode - one was inherited from Compiler-C and shipped there unnoticed
# through 425 cases - and without this the suite hangs instead of reporting it.
cxx1() { ( ulimit -t 10; $CXX1 "$@" < /dev/null ); }
OUT=tests/out-run
# The host target, for a case whose .notarget names it - the same rule
# emit.sh applies to every target, said out loud on every run.
case "$(uname -s)-$(uname -m)" in
    Darwin-arm64) HOST=arm64-darwin ;;
    *) HOST=x86_64-linux ;;
esac

# One case, its report and verdict written beside its output so that the cases can run at once:
# every line it would have printed goes to $OUT/<case>.report, and pass, fail or skip to .verdict.
one() {
  base=$1; src=tests/cases/$base.cpp
  # `<case>.part.cpp` is the second translation unit of <case>, built into its program, not a case.
  case "$base" in *.part) return ;; esac
  part=""; [ -f "tests/cases/$base.part.cpp" ] && part="tests/cases/$base.part.cpp"
  if [ -f "tests/cases/$base.notarget" ] && grep -q "^$HOST\b" "tests/cases/$base.notarget"; then
    echo "  skip $base for $HOST: $(grep "^$HOST\b" "tests/cases/$base.notarget" | sed "s/^$HOST[[:space:]]*//")"
    return
  fi

  flags=""; [ -f "tests/cases/$base.flags" ] && flags=$(cat "tests/cases/$base.flags")
  if [ -f "tests/cases/$base.error" ]; then
    want=$(cat "tests/cases/$base.error")
    if cxx1 $flags -S "$src" -o "$OUT/$base.s" 2>"$OUT/$base.err"; then
      echo "FAIL $base: compiled, and should not have"
      echo fail > "$OUT/$base.verdict"
    elif grep -qF "$want" "$OUT/$base.err"; then
      echo pass > "$OUT/$base.verdict"
    else
      echo "FAIL $base: wanted \"$want\", got:"
      sed 's/^/      /' "$OUT/$base.err"
      echo fail > "$OUT/$base.verdict"
    fi
    return
  fi

  if ! cxx1 $flags "$src" $part -o "$OUT/$base" 2>"$OUT/$base.err"; then
    echo "FAIL $base: did not compile"
    sed 's/^/      /' "$OUT/$base.err"
    echo fail > "$OUT/$base.verdict"
    return
  fi
  # **The runner's own stderr is closed around the run**, so the shell's
  # report of a signal does not land in the suite's output. A case that ends
  # by calling abort - which is what `noexcept-terminates` measures - makes
  # the shell write "Abort trap: 6", in a spelling that differs on each of the
  # three machines and reads like a failure when it is the expected result.
  # The case's own stdout and stderr are captured inside the group either way;
  # only the shell's commentary is dropped. A subshell does not do it: the
  # report comes from the shell that waited, not the one that ran.
  { "$OUT/$base" > "$OUT/$base.out" 2>&1 < /dev/null; } 2>/dev/null || true
  if diff -q "tests/cases/$base.expected" "$OUT/$base.out" >/dev/null; then
    echo pass > "$OUT/$base.verdict"
  else
    echo "FAIL $base:"
    diff "tests/cases/$base.expected" "$OUT/$base.out" | sed 's/^/      /'
    echo fail > "$OUT/$base.verdict"
  fi
}

if [ "${1:-}" = --one ]; then one "$2" > "$OUT/$2.report" 2>&1; exit 0; fi

rm -rf "$OUT"; mkdir -p "$OUT"
# All the cases at once, JOBS of them (the machine's processors by default), then the reports in case order.
JOBS=${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)}
for src in tests/cases/*.cpp; do basename "$src" .cpp; done | xargs -P "$JOBS" -n 1 sh "$0" --one
# **A pass is one of two different things**, counted apart: a case with a recorded
# output printed it, or a case with a recorded refusal was refused with that message.
# The second says the compiler said no where it should; it proves nothing about what
# compiles, and a total that mixed the two read as more than it was (review of 2026-10-08).
pass=0; fail=0; ran=0; refused=0
for src in tests/cases/*.cpp; do
    base=$(basename "$src" .cpp)
    cat "$OUT/$base.report"
    case "$(cat "$OUT/$base.verdict" 2>/dev/null)" in
      pass) pass=$((pass + 1)); if [ -f "tests/cases/$base.error" ]; then refused=$((refused + 1)); else ran=$((ran + 1)); fi ;;
      fail) fail=$((fail + 1)) ;;
    esac
done

# At -O2 a small leaf named in a vtable or a pointer table gets `.p2align 6,,L-1` in front of its label, and one
# called directly or one that calls gets none (2026-12-20) - asked of the .s on both x86 targets.
fa=tests/cases/function-align-indirect.cpp; faok=1
for arch in x86_64-linux x86_64-windows; do
    if cxx1 -nologo -S -O2 -arch $arch "$fa" -o "$OUT/fa-$arch.s" 2>/dev/null; then
        awk 'function check(want) { if (want != (prev ~ /^  \.p2align 6,,/)) bad = 1; seen++ }
             /^(_ZNK2(Sq|Rc)4areaEv|_Z5twicei|_Z6thricei|"\?(area@(Sq|Rc)|twice|thrice)@[^"]*"):$/ { check(1) }
             /^(_Z6directi|_Z6calleri|"\?(direct|caller)@[^"]*"):$/ { check(0) }
             { prev = $0 } END { exit bad || seen != 6 }' "$OUT/fa-$arch.s" || faok=0
    else faok=0; fi
done
if [ $faok = 1 ]; then pass=$((pass + 1)); else
    echo "FAIL $fa: wanted .p2align 6,, before the indirect leaves and none before the direct ones"; fail=$((fail + 1)); fi

# On Windows every function starts a 64-byte line at -O2, in both spellings, and none is moved below it (2026-12-27).
wa=tests/cases/function-align-indirect.cpp; waok=1
for m in masm gnu; do for l in 1 2; do
    cxx1 -nologo -S -O$l -arch x86_64-windows -masm=$m "$wa" -o "$OUT/wa-$m$l.s" 2>/dev/null || waok=0
    awk -v want=$((l - 1)) '
        / SEGMENT ALIGN\(64\) .CODE. COMDAT|^  ALIGN 64$|^  \.balign 64$/ { aligned = 1; next }
        / PROC$|^("\?[^"]*@@[QUY][^"]*"|main):$/ && !/\$catch|\$dtor/ { if (aligned != want) bad = 1; seen++ }
        !/^  \.p2align/ { aligned = 0 }
        END { exit bad || seen < 6 }' "$OUT/wa-$m$l.s" || { waok=0; echo "  -masm=$m -O$l"; }
done; done
if [ $waok = 1 ]; then pass=$((pass + 1)); else
    echo "FAIL $wa: wanted every x86_64-windows function on a 64-byte line at -O2 and none at -O1"; fail=$((fail + 1)); fi

# A quoted pattern is several inputs: -S writes a .s beside each, never all of them to stdout.
mkdir -p "$OUT/pattern"
printf 'int f() { return 1; }\n' > "$OUT/pattern/a.cpp"; printf 'int g() { return 2; }\n' > "$OUT/pattern/b.cpp"
if cxx1 -nologo -S "$OUT/pattern/*.cpp" > "$OUT/pattern/stdout" 2>&1 &&
   [ -s "$OUT/pattern/a.s" ] && [ -s "$OUT/pattern/b.s" ] && [ ! -s "$OUT/pattern/stdout" ]; then
    pass=$((pass + 1))
else
    echo "FAIL a quoted pattern with -S: wanted a.s and b.s and nothing on stdout"; fail=$((fail + 1))
fi

# -g with -O is refused for tms6747 by the driver, and -g alone is not (docs/EXCLUSIONS.md).
dbg=tests/cases/tms6747-debug-optimized.cpp
if ! cxx1 -nologo -S -arch tms6747 -g -O2 "$dbg" -o "$OUT/dbg-O2.s" 2>"$OUT/dbg-O2.err" &&
   grep -qF -- "-g with -O is not supported yet for tms6747" "$OUT/dbg-O2.err" &&
   cxx1 -nologo -S -arch tms6747 -g -O0 "$dbg" -o "$OUT/dbg-O0.s" 2>/dev/null; then  # -O0: CXX1 may carry -O2
    pass=$((pass + 1))
else
    echo "FAIL tms6747 -g: wanted -O2 refused by name and -g alone compiled"; fail=$((fail + 1))
fi

# -g adds .dw records and block labels and changes no instruction - a class holding a reference to a function had
# refused under -g alone, its type record asking the referent's size (1.9's final review).
dbg=tests/cases/reference-to-function-member.cpp
if cxx1 -nologo -S -arch tms6747 -g -O0 "$dbg" -o "$OUT/dbg-ref-g.s" 2>/dev/null &&
   cxx1 -nologo -S -arch tms6747 -O0 "$dbg" -o "$OUT/dbg-ref.s" 2>/dev/null &&
   grep -v '\.dw\|\$blk\$' "$OUT/dbg-ref-g.s" | cmp -s - "$OUT/dbg-ref.s"; then  # a block's labels are no code
    pass=$((pass + 1))
else
    echo "FAIL tms6747 -g: wanted $dbg compiled with -g, and its code the same as without"; fail=$((fail + 1))
fi

# -g on the host writes DWARF the assembler takes: a reference type is a DW_TAG_reference_type a pointer wide, where it
# had been a base type the referent's size - `.byte 604`, refused by the assembler (2026-12-10).
dbg=tests/cases/debug-reference-member.cpp
# A .byte past 255 is asked of the .s too: GNU as only warns about one, so the assembling alone would not catch it on Linux.
if cxx1 -nologo -g -c "$dbg" -o "$OUT/dbg-refmember.o" >/dev/null 2>"$OUT/dbg-refmember.err" &&
   cxx1 -nologo -g -S "$dbg" -o "$OUT/dbg-refmember.s" >/dev/null 2>&1 &&
   ! awk '$1 == ".byte" && $2 + 0 > 255 { bad = 1 } END { exit !bad }' "$OUT/dbg-refmember.s"; then
    pass=$((pass + 1))
else
    echo "FAIL host -g: wanted $dbg assembled with -g"; cat "$OUT/dbg-refmember.err"; fail=$((fail + 1))
fi

echo "run.sh: $pass passed, $fail failed ($ran printed their recorded output, $refused were refused as recorded)"
[ "$fail" -eq 0 ]
