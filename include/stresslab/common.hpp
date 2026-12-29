// stresslab - differential stress tester for competitive programming solutions.
#pragma once

#include <string>
#include <vector>

namespace stresslab {

// Result of running one program once.
struct RunResult {
  int exit_code = -1;
  bool timed_out = false;
  bool spawn_failed = false;
  std::string out;
  std::string err;
  long elapsed_ms = 0;
};

// A program on disk plus fixed arguments.
struct ProgramSpec {
  std::string path;
  std::vector<std::string> args;
};

// Runs `spec` with `input` on stdin. Kills it after `timeout_ms`.
RunResult run_program(const ProgramSpec& spec, const std::string& input, int timeout_ms);

// Strips trailing spaces on every line and trailing blank lines so that
// "3 4\n" and "3 4" compare equal.
std::string normalize(const std::string& s);

// Compares two outputs after normalize().
bool outputs_equal(const std::string& a, const std::string& b);

std::string read_file(const std::string& path);
bool write_file(const std::string& path, const std::string& data);

// One differential test: brute force answer vs fast answer on the same input.
struct CaseResult {
  bool ok = true;
  std::string reason;  // empty when ok
  std::string input;
  std::string expected;
  std::string actual;
  long brute_ms = 0;
  long fast_ms = 0;
};

CaseResult check_case(const ProgramSpec& brute, const ProgramSpec& fast,
                      const std::string& input, int timeout_ms);

// Shrinks a failing input while it keeps failing.
struct ShrinkStats {
  int attempts = 0;
  int kept = 0;
};

// Shrinks `input` while it keeps failing with the same reason as `reason`.
std::string shrink_input(const ProgramSpec& brute, const ProgramSpec& fast,
                         const std::string& input, int timeout_ms,
                         const std::string& reason, ShrinkStats* stats);

// Built-in random input generators.
struct GeneratorConfig {
  std::string kind = "array";  // array | array2d | string
  int max_n = 8;
  int max_m = 8;
  long min_val = -10;
  long max_val = 10;
  std::string alphabet = "ab";
};

std::string generate_input(const GeneratorConfig& cfg, unsigned long long* state);

// Splits text into the units a shrinker may delete: lines, or tokens when the
// input is a single line.
std::vector<std::string> split_units(const std::string& input, bool* is_line_based);

std::string join_units(const std::vector<std::string>& units, bool line_based);

}  // namespace stresslab
