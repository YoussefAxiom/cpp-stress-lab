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
- **Time limits and resource caps.** Every run has a millisecond budget; a solution that hangs is killed and reported as `fast solution timed out`. Each child gets a 1 GiB address-space limit and a 4 MiB file-size limit, and captured output is capped at 1 MiB per stream, so a runaway program is reported as an output-limit hit instead of being compared as an answer.
- **Structure-aware shrinking.** The failing case is parsed back into the shape its generator produced (n, m, values), candidates are rebuilt from that data so the size field always matches the payload, and only cases that still fail with the same fingerprint are kept. Inputs that do not match the generator format are not mangled: the tool says so and skips structural shrinking.
- **Fixed edge cases first.** Every run starts with deterministic cases (a single element, all negative, all equal, sorted both ways, maximum size) before the random ones, so the corners are always covered.
- **Honest failure classes.** A program that cannot be executed is an environment error with exit code `3`, never a counterexample. A different failure class is rejected while shrinking, and when no smaller case is found the tool says exactly that - it does not claim minimality.
- **Wall-clock and CPU time separately.** Reported per run, so a slow filesystem is not mistaken for a slow algorithm.
- **Machine-readable output.** `--report-json` writes the verdict, the case, both answers, the seed, wall and CPU time and the failure fingerprint.
- **Exit codes for scripts.** `0` all tests passed, `1` counterexample found, `2` usage error, `3` environment error.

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
| `--max-shrink-tries N` | attempt budget for shrinking (default `2000`) |
| `--no-shrink` | report the raw failing input without shrinking it |
| `--save PATH` | write the final failing input to a file |
| `--report-json PATH` | write a machine-readable result |
| `--quiet` | print only the verdict |

Both programs read the test case from stdin and print one answer to stdout, exactly like a Codeforces solution.

## A real run

`examples/max_subarray` contains four programs for the classic problem *maximum sum of a non-empty contiguous subarray*: a brute force, a correct Kadane solution, a Kadane with the usual "start the running sum at 0" bug, and one that sorts the array before running Kadane (order matters, so sorting changes the answer).

A solution that is wrong only on unsorted input, found and then shrunk to the smallest case that still shows it:

```
$ ./build/stresslab --brute ./build/demo_brute --fast ./build/demo_fast_sorts_first --iters 200 --seed 1 --max-n 12
stresslab: 200 tests, generator=array, timeout=2000ms, seed=1

COUNTEREXAMPLE on test 11/200
reason: answers differ
shrink: shrunk from 29 to 11 bytes in 21 tries
input:
3
10 -1 10
expected (brute): 19
actual (fast):    20
time: brute 1ms wall / 0ms cpu, fast 1ms wall / 0ms cpu
```

The `200 tests` on the first line is stresslab's own count of generated cases for that run, set by `--iters 200`; it is not this repository's unit tests. Those are in the Tests section below, and CI runs them on every push.

The random case was 29 bytes; the shrunken case is three numbers, and you can see the bug in it without opening a debugger.

The Kadane bug is caught immediately by the fixed edge cases (the single negative number case is test 1), and shrinking correctly reports that nothing smaller exists:

```
$ ./build/stresslab --brute ./build/demo_brute --fast ./build/demo_fast_buggy --iters 200 --seed 1
COUNTEREXAMPLE on test 1/200
reason: answers differ
shrink: no smaller case found in 0 tries (not a proof of minimality)
input:
1
-10
expected (brute): -10
actual (fast):    0
```

The correct solution passes the same run:

```
$ ./build/stresslab --brute ./build/demo_brute --fast ./build/demo_fast --iters 200 --seed 1 --quiet
OK: 200 tests passed, no counterexample found
```

A program that cannot be run is reported as an environment problem, not as a bug in the code:

```
$ ./build/stresslab --brute ./build/demo_brute --fast ./build/nope --iters 1
environment error: cannot execute ./build/nope (No such file or directory)
check the path and that the file is executable; nothing was tested
$ echo $?
3
```

## How shrinking works

1. Parse the failing case back into the generator's shape: `n` and the values for `array`, `n`, `m` and the grid for `array2d`, `n` and the payload for `string`. If the case does not parse, structural shrinking is skipped and the tool says so.
2. Generate candidates from that structure: halve the length from the front and from the back, drop a single element (or a row or a column), and rebuild the case from the parsed data so the count field always matches the payload.
3. Accept a candidate only when it is still a valid case **and** it fails with the same fingerprint as the original: the reason string plus whether the two answers are non-empty. This is a heuristic, not a proof that the same line of code is at fault, and the README says so rather than claiming more.
4. Stop at the `--max-shrink-tries` budget and say when the budget ran out.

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

`ctest` runs 157 assertions plus two command-line checks. The assertions cover output normalisation, stdin/stdout capture, the timeout path, a missing binary, pass and fail detection, structural shrinking (the shrunken case still parses, still fails, and keeps the offending value), the shrink budget, the fallback when the input does not match the generator format, the environment-error path, the output cap, and generator determinism, bounds and edge cases. The command-line checks assert that a missing program exits `3` with a clear message and that `--seed 0` is rejected with exit `2`. CI also runs the harness end to end: the buggy solution must be caught (exit `1`), the correct one must pass (exit `0`), and a missing binary must exit `3`.

---

## بالعربي

**أداة اختبار عشوائي (Stress Testing) لحلول المسابقات.**

الفكرة: انت كتبت حل سريع وانت متأكد إنه صح، لكن جواب غلط على تست مخفي ومش عارف أنهي input اللي بيكسره. الأداة دي بتولّد مئات الحالات العشوائية، بتشغّل حلّك جنب حل بطيء بس مضمون صح، ولما الإجابتين يختلفوا بتصغّر الحالة الفاشلة لأصغر input لسه بيفشل.

**المميزات**

- مقارنة الإجابات بعد تجاهل المسافات الزائدة وآخر السطور الفاضية.
- مولّدات جاهزة: `array` و`array2d` و`string` بحدود حجم وقيم تتحكم فيها، وبـ seed ثابت فالتجربة تتكرر بالظبط.
- حد زمني لكل تشغيل بالمللي ثانية؛ الحل اللي بيعلّق بيتقتل ويتقال عليه `timed out` بدل ما الأداة تتجمّد.
- تصغير واعي بالصيغة: الحالة بتتحلّل لعدد العناصر والقيم، وأي حالة مصغّرة بتتبني من جديد فالعدد دايمًا مطابق للمحتوى. الحالات اللي مش متوافقة مع صيغة المولّد بيقول عليها ومش بيشوّهها.
- حالات حدية ثابتة بتتجرّب الأول (عنصر واحد، كله سالب، كله متساوي، مرتّب تصاعدي وتنازلي، أكبر حجم) قبل العشوائي.
- البرنامج اللي مش بيتشغّل بيتعامل كخطأ بيئة برمز خروج `3`، مش كحالة فاشلة في الكود.
- سقف لمخرجات البرنامج (١ ميجا لكل ستريم) وحدود موارد للعملية، وتجاوزها بيتقال كحالة منفصلة.
- وقت الحائط ووقت المعالج بيتقاسوا منفصلين.
- مخرجات JSON للأتمتة (فيها الـseed ووقت الحائط ووقت المعالج وبصمة الفشل)، وأكواد خروج واضحة: `0` نجاح، `1` لقى حالة فاشلة، `2` خطأ في الاستخدام، `3` خطأ بيئة.

**البناء**

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

**مثال حقيقي للتصغير** — حل بيعمل sort قبل Kadane (والترتيب مهم في المسألة دي)، فبيغلط على أي مصفوفة مش مرتبة:

```
$ ./build/stresslab --brute ./build/demo_brute --fast ./build/demo_fast_sorts_first --iters 200 --seed 1 --max-n 12
COUNTEREXAMPLE on test 11/200
reason: answers differ
shrink: shrunk from 29 to 11 bytes in 21 tries
input:
3
10 -1 10
expected (brute): 19
actual (fast):    20
```

رقم `200` في أول سطر هو عدد الحالات اللي الأداة ولّدتها في التشغيل ده (`--iters 200`)، مش عدد اختبارات الريبو. اختبارات الريبو نفسها في قسم الاختبارات تحت، والـCI بيشغّلها على كل push.

الحالة العشوائية كانت ٢٩ بايت، والتصغير وصلها لثلاث أرقام الغلطة باينة فيها على طول.

ولو مفيش حالة أصغر، الأداة بتقول "no smaller case found" — مش بتدّعي إن الحالة مثالية.

**المشروع مبني بـ:** C++17، CMake، اختبارات وحدة (157 تأكيد) وCI على GitHub Actions، من غير أي مكتبات خارجية.

## License

MIT

## Interview question

**Your shrinker reports the smallest failing case it found. When is that claim false, and what does the tool say instead?**

Shrinking is greedy and local: it rebuilds candidates from the parsed structure of the failing case and keeps only those that still fail with the same fingerprint. That can stop at a local minimum where no single smaller candidate fails, and it never explores combinations. So the tool says "no smaller case found", not "minimal" - and when the input does not match the generator's format it skips structural shrinking and says so rather than mangling the case.
