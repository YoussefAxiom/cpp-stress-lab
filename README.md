# stresslab

**A differential stress tester for competitive programming solutions.**

You wrote a fast solution. You believe it is correct. One hidden test says otherwise, and you have no idea which input breaks it. `stresslab` finds that input for you: it generates hundreds of random cases, runs your solution against a slow but obviously correct brute force, and when the answers disagree it shrinks the failing case down to the smallest input that still breaks it.

Written in C++17 with no dependencies, built with CMake, tested in CI.

[![ci](https://github.com/YoussefAxiom/cpp-stress-lab/actions/workflows/ci.yml/badge.svg)](https://github.com/YoussefAxiom/cpp-stress-lab/actions/workflows/ci.yml)

## Why it exists

On Codeforces and in ICPC contests the usual workflow is: solve, submit, get `Wrong answer on test 7`, and then guess what the corner case was. Guessing is slow and unreliable. Stress testing turns that guess into a two-second command, and shrinking turns a 200-element failing array into a two-line example you can read and debug.

## Features

- **Differential testing.** Runs two binaries on the same stdin and compares stdout after normalising whitespace, so `3 4\n` and `3 4` count as equal.
- **Built-in generators.** `array`, `array2d` and `string` cases with configurable size and value ranges, seeded so every run is reproducible.
- **Time limits.** Every run has a millisecond budget; a solution that hangs is killed and reported as `fast solution timed out` instead of freezing the harness.
- **Automatic shrinking.** Chunk-deletion delta debugging over lines (or tokens for single-line input) keeps deleting pieces of the failing case as long as it keeps failing the same way.
- **Honest failures.** A candidate that crashes or fails for a *different* reason is rejected during shrinking, so you never get a "minimal case" that is really a different bug or an invalid input.
- **Machine-readable output.** `--report-json` writes the verdict, the case, the expected and actual answers and the seed.
- **Exit codes for scripts.** `0` all tests passed, `1` counterexample found, `2` usage error.

## Build

```bash
git clone https://github.com/YoussefAxiom/cpp-stress-lab
cd cpp-stress-lab
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Requires a C++17 compiler and CMake 3.16 or newer. Tested with GCC 11 on Linux; the process runner uses POSIX `fork`/`exec`, so Linux and macOS are the supported platforms.

## Usage

```bash
./build/stresslab --brute ./build/demo_brute --fast ./build/demo_fast_buggy
```

| Flag | Meaning |
| --- | --- |
| `--brute PATH` | slow but obviously correct solution (required) |
| `--fast PATH` | solution under test (required) |
| `--iters N` | number of random tests (default `200`) |
| `--timeout-ms N` | per-run time limit in ms (default `2000`) |
| `--seed N` | generator seed, so a failure can be replayed (default `1`) |
| `--gen array\|array2d\|string` | built-in generator (default `array`) |
| `--max-n N`, `--max-m N` | upper bounds for generated sizes (default `8`) |
| `--min-val N`, `--max-val N` | value range in generated data (default `-10`..`10`) |
| `--alphabet STR` | characters used by the string generator (default `ab`) |
| `--no-shrink` | report the raw failing input without minimising it |
| `--save PATH` | write the final failing input to a file |
| `--report-json PATH` | write a machine-readable result |
| `--quiet` | print only the verdict |

Both programs read the test case from stdin and print one answer to stdout, exactly like a Codeforces solution.

## A real run

`examples/max_subarray` contains three programs for the classic problem *maximum sum of a non-empty contiguous subarray*: a brute force, a correct Kadane solution, and a version with the most common Kadane bug (starting the running sum at `0`, which is wrong when every number is negative).

```
$ ./build/stresslab --brute ./build/demo_brute --fast ./build/demo_fast_buggy --iters 200 --seed 1
stresslab: 200 tests, generator=array, timeout=2000ms, seed=1
  20/200 passed

COUNTEREXAMPLE on test 23/200
reason: answers differ
shrink: already minimal (4 tries)
input:
1
-9
expected (brute): -9
actual (fast):    0
time: brute 1ms, fast 1ms
```

Twenty-two random arrays passed before the harness hit the corner case, and the shrunk input is the smallest one that shows the bug: a single negative number, where the answer must be `-9` and the buggy solution prints `0`.

The correct solution passes the same run:

```
$ ./build/stresslab --brute ./build/demo_brute --fast ./build/demo_fast --iters 200 --seed 1 --quiet
OK: 200 tests passed, no counterexample found
```

## How shrinking works

1. Split the failing input into units: lines, or whitespace-separated tokens when the input is a single line.
2. Try deleting chunks of size `n/2`, `n/4`, ... `1`. Every time a deletion still produces the same failure reason, keep it and restart from that point.
3. Finish with a single-unit pass so no redundant token survives.
4. Re-run the final case once and print the expected and actual answers for it.

The same-reason rule is what keeps shrinking useful: a candidate that makes the brute force crash, or makes the fast solution time out, is not a smaller version of your bug.

## Project layout

```
include/stresslab/common.hpp   types and the public interface
src/runner.cpp                 fork/exec with temp files, timeout, output capture
src/generate.cpp               seeded generators and input splitting
src/shrink.cpp                 delta-debugging shrinker
src/main.cpp                   CLI, orchestration, reporting
tests/test_core.cpp            unit tests for the runner, comparer, shrinker, generator
tests/helpers/                 small programs used by the tests
examples/max_subarray/         brute, correct and buggy solutions
.github/workflows/ci.yml       build, unit tests, and two end-to-end checks
```

## Tests

`ctest` runs 126 assertions covering output normalisation, stdin/stdout capture, the timeout path, a missing binary, pass and fail detection, shrinking (including that the shrunk case still fails), unit splitting, and generator determinism and bounds. CI also runs the harness end to end twice: once against the buggy solution (which must be caught, exit code `1`) and once against the correct one (which must pass).

---

## بالعربي

**أداة اختبار عشوائي (Stress Testing) لحلول المسابقات.**

الفكرة: انت كتبت حل سريع وانت متأكد إنه صح، لكن جواب غلط على تست مخفي ومش عارف أنهي input اللي بيكسره. الأداة دي بتولّد مئات الحالات العشوائية، بتشغّل حلّك جنب حل بطيء بس مضمون صح، ولما الإجابتين يختلفوا بتصغّر الحالة الفاشلة لأصغر input لسه بيفشل.

**المميزات**

- مقارنة الإجابات بعد تجاهل المسافات الزائدة وآخر السطور الفاضية.
- مولّدات جاهزة: `array` و`array2d` و`string` بحدود حجم وقيم تتحكم فيها، وبـ seed ثابت فالتجربة تتكرر بالظبط.
- حد زمني لكل تشغيل بالمللي ثانية؛ الحل اللي بيعلّق بيتقتل ويتقال عليه `timed out` بدل ما الأداة تتجمّد.
- تصغير تلقائي (delta debugging) بيشيل أجزاء من الحالة طول ما الفشل مستمر.
- التصغير بيقبل الحالات اللي بتفشل **بنفس السبب** بس، فمش هيوريك حالة صغيرة بتنهار لسبب تاني.
- مخرجات JSON للأتمتة، وأكواد خروج واضحة: `0` نجاح، `1` لقى حالة فاشلة، `2` خطأ في الاستخدام.

**البناء**

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

**مثال حقيقي** — مسألة أكبر مجموع لمصفوفة متصلة، بمقارنة حل Kadane اللي فيه الغلطة الشهيرة (بيبدأ المجموع من صفر) مع الحل البطيء:

```
$ ./build/stresslab --brute ./build/demo_brute --fast ./build/demo_fast_buggy --iters 200 --seed 1
COUNTEREXAMPLE on test 23/200
reason: answers differ
shrink: already minimal (4 tries)
input:
1
-9
expected (brute): -9
actual (fast):    0
```

أصغر حالة بتوضح الغلطة: رقم سالب واحد، الإجابة الصح `-9` والحل الغلطان بيطبع `0`.

**المشروع مبني بـ:** C++17، CMake، اختبارات وحدة (126 تأكيد) وCI على GitHub Actions، من غير أي مكتبات خارجية.

## License

MIT
