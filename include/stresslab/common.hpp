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
  bool output_limit_hit = false;  // the program wrote more than the cap
  std::string out;
  std::string err;
  long wall_ms = 0;  // wall-clock time, includes scheduling and I/O
  long cpu_ms = 0;   // user + system CPU time of the child
};

// Output is capped so a runaway program cannot exhaust memory. Anything beyond
// this is reported as an output-limit hit, not compared as an answer.
constexpr std::size_t kMaxCapturedOutput = 1u << 20;  // 1 MiB per stream
// Address space and CPU limits applied inside the child before exec.
constexpr long kChildAddressSpaceBytes = 1L << 30;  // 1 GiB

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
  bool environment_error = false;  // the program could not be run at all
  std::string input;
  std::string expected;
  std::string actual;
  long brute_ms = 0;
  long fast_ms = 0;
  long brute_cpu_ms = 0;
  long fast_cpu_ms = 0;
  // Fingerprint of the failure: the reason plus whether the two answers are
  // structurally different. Two failures with the same fingerprint are treated
  // as the same bug while shrinking - a heuristic, not a proof.
  std::string fingerprint() const;
};

CaseResult check_case(const ProgramSpec& brute, const ProgramSpec& fast,
                      const std::string& input, int timeout_ms);

// Shrinks a failing input while it keeps failing.
struct ShrinkStats {
  int attempts = 0;
  int kept = 0;
  bool skipped = false;   // input did not match the generator format
  bool hit_cap = false;   // the attempt budget ran out before shrinking stopped
};

// A test case parsed back into the shape its generator produced, so a shrinker
// can rewrite the size fields instead of leaving an inconsistent input.
enum class InputKind { kArray, kArray2d, kString, kUnknown };

struct CaseData {
  InputKind kind = InputKind::kUnknown;
  int n = 0;
  int m = 0;
  std::vector<long long> values;  // array: n items, array2d: n*m items
  std::string text;               // string generator payload
};

bool parse_case(const std::string& kind, const std::string& input, CaseData* out);
std::string format_case(const CaseData& data);
std::vector<CaseData> shrink_candidates(const CaseData& data);
bool case_is_valid(const CaseData& data);

// Shrinks `input` while it keeps failing with the same reason as `reason`.
// Only inputs that still parse under the generator's format are kept, so a
// shrunken case is always a case the generator could have produced.
// `fingerprint` is CaseResult::fingerprint() of the failure being shrunk.
std::string shrink_input(const std::string& kind, const ProgramSpec& brute,
                         const ProgramSpec& fast, const std::string& input,
                         int timeout_ms, const std::string& fingerprint,
                         int max_tries, ShrinkStats* stats);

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

// Deterministic edge cases tried before any random input, so a run always
// covers the corners a random generator can miss: a single element, all
// negative, all equal, sorted, and the maximum size.
int edge_case_count(const GeneratorConfig& cfg);
std::string edge_case_input(const GeneratorConfig& cfg, int index);

// Splits text into the units a shrinker may delete: lines, or tokens when the
// input is a single line.
std::vector<std::string> split_units(const std::string& input, bool* is_line_based);

std::string join_units(const std::vector<std::string>& units, bool line_based);

}  // namespace stresslab
