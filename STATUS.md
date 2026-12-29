# Status

| item | status | evidence |
| --- | --- | --- |
| Differential stress tester (C++17, no dependencies) | done | `src/`, `include/`, CMake build, `ctest` |
| Tests | done | `tests/`, run in CI on every push |
| Generators, shrinking, resource caps | done | described in the README with the flags that control them |
| CI | done | `.github/workflows/ci.yml` |

## Mastery

| level | state | evidence |
| --- | --- | --- |
| Uploaded | done | this repository |
| Explained | done | the README explains differential testing, fingerprints, resource caps and the failure classes |
| Practiced | done | built, run against the demo pair, and covered by the test suite |
| Mastered | **not claimed** | would need a real counterexample found on a problem this tool did not write itself |
