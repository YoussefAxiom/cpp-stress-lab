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
  CHECK(r.wall_ms >= 140);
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
  const std::string input = "6\n1 2 3 9 4 5\n";
  CaseData parsed;
  CHECK(parse_case("array", input, &parsed));
  const CaseResult first = check_case(upper, big, input, 2000);
  CHECK(!first.ok);
  ShrinkStats stats;
  const std::string shrunk =
      shrink_input("array", upper, big, input, 2000, first.fingerprint(), 200, &stats);
  CHECK(shrunk.size() < input.size());
  const CaseResult after = check_case(upper, big, shrunk, 2000);
  CHECK(!after.ok);  // the failure survived the shrinking

  // The shrunken case must still be a case the generator could have produced:
  // a valid count on the first line and exactly that many numbers after it.
  CaseData shrunk_case;
  CHECK(parse_case("array", shrunk, &shrunk_case));
  CHECK(case_is_valid(shrunk_case));
}

void test_shrinker_keeps_the_format() {
  ProgramSpec upper{helper("echo_upper"), {}};
  ProgramSpec big{helper("fail_on_big"), {}};
  const std::string input = "4\n1 2 9 3\n";
  const CaseResult first = check_case(upper, big, input, 2000);
  const std::string shrunk =
      shrink_input("array", upper, big, input, 2000, first.fingerprint(), 200, nullptr);

  CaseData parsed;
  CHECK(parse_case("array", shrunk, &parsed));
  CHECK(case_is_valid(parsed));
  CHECK(parsed.n == (int)parsed.values.size());
  CHECK(shrunk.find("9") != std::string::npos);  // the number that breaks it survives
}

void test_shrink_budget_is_respected() {
  ProgramSpec upper{helper("echo_upper"), {}};
  ProgramSpec big{helper("fail_on_big"), {}};
  const std::string input = "6\n1 2 3 9 4 5\n";
  const CaseResult first = check_case(upper, big, input, 2000);
  ShrinkStats stats;
  shrink_input("array", upper, big, input, 2000, first.fingerprint(), 1, &stats);
  CHECK(stats.attempts <= 1);
  CHECK(stats.hit_cap);
}

void test_unparseable_input_falls_back_safely() {
  ProgramSpec upper{helper("echo_upper"), {}};
  ProgramSpec big{helper("fail_on_big"), {}};
  const std::string input = "hello 9 world\n";
  const CaseResult first = check_case(upper, big, input, 2000);
  ShrinkStats stats;
  const std::string out =
      shrink_input("array", upper, big, input, 2000, first.fingerprint(), 100, &stats);
  CHECK(stats.skipped);       // the tool says it could not parse the format
  CHECK(!out.empty());        // and still returns something usable
}

void test_missing_program_is_an_environment_error() {
  ProgramSpec missing{"/nonexistent/binary", {}};
  ProgramSpec upper{helper("echo_upper"), {}};
  const CaseResult r = check_case(missing, upper, "1\n", 2000);
  CHECK(!r.ok);
  CHECK(r.environment_error);
  CHECK(r.reason.find("could not run") != std::string::npos);
}

void test_output_cap_is_reported_separately() {
  ProgramSpec upper{helper("echo_upper"), {}};
  ProgramSpec flood{helper("flood"), {}};
  const CaseResult r = check_case(upper, flood, "1\n", 5000);
  CHECK(!r.ok);
  CHECK(!r.environment_error);
  CHECK(r.reason.find("output cap") != std::string::npos);
}

void test_edge_cases_are_valid() {
  GeneratorConfig cfg;
  cfg.kind = "array";
  cfg.max_n = 6;
  cfg.min_val = -5;
  cfg.max_val = 5;
  const int count = edge_case_count(cfg);
  CHECK(count > 0);
  for (int i = 0; i < count; ++i) {
    CaseData parsed;
    CHECK(parse_case(cfg.kind, edge_case_input(cfg, i), &parsed));
    CHECK(case_is_valid(parsed));
  }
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
  test_shrinker_keeps_the_format();
  test_shrink_budget_is_respected();
  test_unparseable_input_falls_back_safely();
  test_missing_program_is_an_environment_error();
  test_output_cap_is_reported_separately();
  test_edge_cases_are_valid();
  test_split_units();
  test_generator_is_deterministic();
  test_generator_bounds();

  std::cout << g_checks << " checks, " << g_failures << " failures\n";
  return g_failures == 0 ? 0 : 1;
}
