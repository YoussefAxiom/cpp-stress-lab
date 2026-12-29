// Unit tests for stresslab's core pieces. No external test framework: a few
// macros keep the build dependency-free, which is the point of the project.
#include <cstdlib>
#include <iostream>
#include <string>

#include "stresslab/common.hpp"

namespace {

int g_failures = 0;
int g_checks = 0;

void check(bool condition, const std::string& what, const std::string& file, int line) {
  ++g_checks;
  if (!condition) {
    ++g_failures;
    std::cerr << "FAIL " << file << ":" << line << "  " << what << "\n";
  }
}

#define CHECK(cond) check((cond), #cond, __FILE__, __LINE__)

using namespace stresslab;

std::string helper(const std::string& name) { return std::string(HELPERS_DIR) + "/helper_" + name; }

void test_normalize() {
  CHECK(normalize("3 4\n") == "3 4");
  CHECK(normalize("3 4  \n\n\n") == "3 4");
  CHECK(normalize("a\r\nb\r\n") == "a\nb");
  CHECK(normalize("") == "");
  CHECK(normalize("\n\n") == "");
  CHECK(outputs_equal("1 2\n", "1 2"));
  CHECK(!outputs_equal("1 2", "1 3"));
}

void test_runner_capture() {
  ProgramSpec spec{helper("echo_upper"), {}};
  const RunResult r = run_program(spec, "hello\nworld\n", 2000);
  CHECK(!r.timed_out);
  CHECK(r.exit_code == 0);
  CHECK(normalize(r.out) == "HELLO\nWORLD");
}

void test_runner_timeout() {
  ProgramSpec spec{helper("sleeper"), {}};
  const RunResult r = run_program(spec, "", 150);
  CHECK(r.timed_out);
  CHECK(r.elapsed_ms >= 140);
}

void test_missing_binary() {
  ProgramSpec spec{"/nonexistent/binary", {}};
  const RunResult r = run_program(spec, "", 100);
  CHECK(r.spawn_failed);
}

void test_check_case_pass_and_fail() {
  ProgramSpec upper{helper("echo_upper"), {}};
  ProgramSpec big{helper("fail_on_big"), {}};

  const CaseResult same = check_case(upper, upper, "abc\n", 2000);
  CHECK(same.ok);

  const CaseResult diff = check_case(upper, big, "1 9\n", 2000);
  CHECK(!diff.ok);
  CHECK(diff.reason == "answers differ");
  CHECK(normalize(diff.expected) == "1 9");
  CHECK(normalize(diff.actual) == "overflow");
}

void test_shrink_reduces_input() {
  ProgramSpec upper{helper("echo_upper"), {}};
  ProgramSpec big{helper("fail_on_big"), {}};
  const std::string input = "1\n2\n3\n9\n4\n5\n";
  const std::string shrunk = shrink_input(upper, big, input, 2000, "answers differ", nullptr);
  CHECK(shrunk.size() < input.size());
  const CaseResult after = check_case(upper, big, shrunk, 2000);
  CHECK(!after.ok);  // the failure survived the shrinking
}

void test_split_units() {
  bool lines = true;
  const auto line_units = split_units("3\n1 2 3\n", &lines);
  CHECK(lines);
  CHECK(line_units.size() == 2);

  bool tokens = true;
  const auto token_units = split_units("1 2 3 4", &tokens);
  CHECK(!tokens);
  CHECK(token_units.size() == 4);
}

void test_generator_is_deterministic() {
  GeneratorConfig cfg;
  cfg.kind = "array";
  cfg.max_n = 6;
  cfg.min_val = -5;
  cfg.max_val = 5;
  unsigned long long a = 42, b = 42;
  CHECK(generate_input(cfg, &a) == generate_input(cfg, &b));

  unsigned long long c = 43;
  CHECK(generate_input(cfg, &a) != generate_input(cfg, &c));
}

void test_generator_bounds() {
  GeneratorConfig cfg;
  cfg.kind = "array";
  cfg.max_n = 5;
  cfg.min_val = 0;
  cfg.max_val = 3;
  unsigned long long state = 7;
  for (int i = 0; i < 50; ++i) {
    const std::string input = generate_input(cfg, &state);
    CHECK(!input.empty());
    CHECK(input.find('\n') != std::string::npos);
  }
}

}  // namespace

int main() {
  test_normalize();
  test_runner_capture();
  test_runner_timeout();
  test_missing_binary();
  test_check_case_pass_and_fail();
  test_shrink_reduces_input();
  test_split_units();
  test_generator_is_deterministic();
  test_generator_bounds();

  std::cout << g_checks << " checks, " << g_failures << " failures\n";
  return g_failures == 0 ? 0 : 1;
}
