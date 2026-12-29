// stresslab - differential stress tester for competitive programming solutions.
//
// Usage:
//   stresslab --brute ./brute --fast ./fast [options]
//
// It generates random inputs, runs both programs on each one, and reports the
// first input where the answers differ (after shrinking it to a small case).

#include "stresslab/common.hpp"

#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>

namespace {

using namespace stresslab;

void usage() {
  std::cout <<
      "stresslab - find the input that breaks your solution\n"
      "\n"
      "Usage:\n"
      "  stresslab --brute PATH --fast PATH [options]\n"
      "\n"
      "Required:\n"
      "  --brute PATH        slow but obviously correct solution\n"
      "  --fast PATH         solution under test\n"
      "\n"
      "Options:\n"
      "  --iters N           number of random tests (default 200)\n"
      "  --timeout-ms N      per-run time limit in ms (default 2000)\n"
      "  --seed N            generator seed (default 1)\n"
      "  --gen array|array2d|string   built-in generator (default array)\n"
      "  --max-n N           largest n the generator may pick (default 8)\n"
      "  --max-m N           largest m for array2d (default 8)\n"
      "  --min-val N         smallest value in generated data (default -10)\n"
      "  --max-val N         largest value in generated data (default 10)\n"
      "  --alphabet STR      characters for the string generator (default ab)\n"
      "  --no-shrink         report the raw failing input without shrinking\n"
      "  --max-shrink-tries N  attempt budget for shrinking (default 2000)\n"
      "  --save PATH         write the final failing input to PATH\n"
      "  --report-json PATH  write a machine-readable result to PATH\n"
      "  --quiet             only print the verdict line\n"
      "  -h, --help          this text\n"
      "\n"
      "Exit codes: 0 all tests passed, 1 a counterexample was found, 2 usage error,\n"
      "            3 environment error (a program could not be run at all).\n";
}

bool needs_value(const std::string& flag) {
  return flag == "--brute" || flag == "--fast" || flag == "--iters" ||
         flag == "--timeout-ms" || flag == "--seed" || flag == "--gen" ||
         flag == "--max-n" || flag == "--max-m" || flag == "--min-val" ||
         flag == "--max-val" || flag == "--alphabet" || flag == "--save" ||
         flag == "--report-json" || flag == "--max-shrink-tries";
}

std::string json_escape(const std::string& s) {
  std::string out;
  for (char c : s) {
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if (static_cast<unsigned char>(c) < 0x20) {
          char buf[8];
          std::snprintf(buf, sizeof(buf), "\\u%04x", c);
          out += buf;
        } else {
          out.push_back(c);
        }
    }
  }
  return out;
}

}  // namespace

int main(int argc, char** argv) {
  ProgramSpec brute;
  ProgramSpec fast;
  int iters = 200;
  int timeout_ms = 2000;
  unsigned long long seed = 1;
  bool shrink = true;
  bool quiet = false;
  int max_shrink_tries = 2000;
  std::string save_path;
  std::string json_path;
  GeneratorConfig gen;

  for (int i = 1; i < argc; ++i) {
    std::string flag = argv[i];
    if (flag == "-h" || flag == "--help") { usage(); return 0; }
    if (flag == "--no-shrink") { shrink = false; continue; }
    if (flag == "--quiet") { quiet = true; continue; }
    if (!needs_value(flag)) {
      std::cerr << "unknown option: " << flag << "\n";
      return 2;
    }
    if (i + 1 >= argc) {
      std::cerr << "missing value for " << flag << "\n";
      return 2;
    }
    const std::string value = argv[++i];
    try {
      if (flag == "--brute") brute.path = value;
      else if (flag == "--fast") fast.path = value;
      else if (flag == "--iters") iters = std::stoi(value);
      else if (flag == "--timeout-ms") timeout_ms = std::stoi(value);
      else if (flag == "--seed") seed = std::stoull(value);
      else if (flag == "--gen") gen.kind = value;
      else if (flag == "--max-n") gen.max_n = std::stoi(value);
      else if (flag == "--max-m") gen.max_m = std::stoi(value);
      else if (flag == "--min-val") gen.min_val = std::stol(value);
      else if (flag == "--max-val") gen.max_val = std::stol(value);
      else if (flag == "--alphabet") gen.alphabet = value;
      else if (flag == "--max-shrink-tries") max_shrink_tries = std::stoi(value);
      else if (flag == "--save") save_path = value;
      else if (flag == "--report-json") json_path = value;
    } catch (const std::exception&) {
      std::cerr << "bad numeric value for " << flag << ": " << value << "\n";
      return 2;
    }
  }

  if (brute.path.empty() || fast.path.empty()) {
    std::cerr << "both --brute and --fast are required\n\n";
    usage();
    return 2;
  }
  if (iters <= 0 || timeout_ms <= 0) {
    std::cerr << "--iters and --timeout-ms must be positive\n";
    return 2;
  }
  if (max_shrink_tries <= 0) {
    std::cerr << "--max-shrink-tries must be positive\n";
    return 2;
  }
  if (seed == 0) {
    std::cerr << "--seed must be 1 or greater (0 would make every run identical to the default)\n";
    return 2;
  }
  // Environment problems are not counterexamples: check both programs up front
  // so a missing binary or a typo in a path exits 3 before any test runs.
  for (const ProgramSpec* spec : {&brute, &fast}) {
    if (access(spec->path.c_str(), X_OK) != 0) {
      std::cerr << "environment error: cannot execute " << spec->path << " ("
                << std::strerror(errno) << ")\n";
      std::cerr << "check the path and that the file is executable; nothing was tested\n";
      return 3;
    }
  }
  if (gen.kind != "array" && gen.kind != "array2d" && gen.kind != "string") {
    std::cerr << "unknown generator: " << gen.kind << "\n";
    return 2;
  }
  if (gen.alphabet.empty()) gen.alphabet = "ab";

  if (!quiet) {
    std::cout << "stresslab: " << iters << " tests, generator=" << gen.kind
              << ", timeout=" << timeout_ms << "ms, seed=" << seed << "\n";
  }

  unsigned long long state = seed ? seed : 1;
  const int report_every = iters >= 10 ? iters / 10 : 1;

  const int edges = edge_case_count(gen);
  for (int i = 1; i <= iters; ++i) {
    // Edge cases first (deterministic), then random cases from the seeded generator.
    const std::string input = (i <= edges) ? edge_case_input(gen, i - 1)
                                           : generate_input(gen, &state);
    const CaseResult r = check_case(brute, fast, input, timeout_ms);
    if (!r.ok && r.environment_error) {
      std::cerr << "environment error while running a program: " << r.reason << "\n";
      std::cerr << "this is a setup problem, not a counterexample\n";
      return 3;
    }
    if (!r.ok) {
      std::string final_input = r.input;
      std::string shrink_note = "shrinking disabled";
      if (shrink) {
        ShrinkStats stats;
        const std::string shrunk = shrink_input(gen.kind, brute, fast, r.input, timeout_ms,
                                                r.fingerprint(), max_shrink_tries, &stats);
        if (shrunk.size() < r.input.size()) {
          final_input = shrunk;
          shrink_note = "shrunk from " + std::to_string(r.input.size()) + " to " +
                        std::to_string(shrunk.size()) + " bytes in " +
                        std::to_string(stats.attempts) + " tries";
        } else if (stats.skipped) {
          shrink_note = "not shrunk: the input does not match the " + gen.kind +
                        " generator format";
        } else {
          shrink_note = "no smaller case found in " + std::to_string(stats.attempts) +
                        " tries (not a proof of minimality)";
        }
        if (stats.hit_cap) shrink_note += " [stopped at --max-shrink-tries]";
      }
      const CaseResult final_case = check_case(brute, fast, final_input, timeout_ms);

      std::cout << "\nCOUNTEREXAMPLE on test " << i << "/" << iters << "\n";
      std::cout << "reason: " << r.reason << "\n";
      std::cout << "shrink: " << shrink_note << "\n";
      std::cout << "input:\n" << final_input;
      if (!final_input.empty() && final_input.back() != '\n') std::cout << "\n";
      std::cout << "expected (brute): " << (final_case.expected.empty() ? "<empty>" : final_case.expected) << "\n";
      std::cout << "actual (fast):    " << (final_case.actual.empty() ? "<empty>" : final_case.actual) << "\n";
      std::cout << "time: brute " << final_case.brute_ms << "ms wall / " << final_case.brute_cpu_ms
                << "ms cpu, fast " << final_case.fast_ms << "ms wall / " << final_case.fast_cpu_ms
                << "ms cpu\n";

      if (!save_path.empty()) {
        if (write_file(save_path, final_input)) {
          std::cout << "saved failing input to " << save_path << "\n";
        } else {
          std::cerr << "could not write " << save_path << "\n";
        }
      }
      if (!json_path.empty()) {
        std::string json = "{\n";
        json += "  \"status\": \"counterexample\",\n";
        json += "  \"test_index\": " + std::to_string(i) + ",\n";
        json += "  \"tests_run\": " + std::to_string(iters) + ",\n";
        json += "  \"reason\": \"" + json_escape(r.reason) + "\",\n";
        json += "  \"input\": \"" + json_escape(final_input) + "\",\n";
        json += "  \"expected\": \"" + json_escape(final_case.expected) + "\",\n";
        json += "  \"actual\": \"" + json_escape(final_case.actual) + "\",\n";
        json += "  \"generator\": \"" + json_escape(gen.kind) + "\",\n";
        json += "  \"seed\": " + std::to_string(seed) + ",\n";
        json += "  \"wall_ms\": " + std::to_string(final_case.fast_ms) + ",\n";
        json += "  \"cpu_ms\": " + std::to_string(final_case.fast_cpu_ms) + ",\n";
        json += "  \"fingerprint\": \"" + json_escape(final_case.fingerprint()) + "\"\n";
        json += "}\n";
        if (!write_file(json_path, json)) std::cerr << "could not write " << json_path << "\n";
      }
      return 1;
    }
    if (!quiet && (i % report_every == 0)) {
      std::cout << "  " << i << "/" << iters << " passed\n";
    }
  }

  std::cout << "OK: " << iters << " tests passed, no counterexample found\n";
  if (!json_path.empty()) {
    std::string json = "{\n  \"status\": \"ok\",\n  \"tests_run\": " + std::to_string(iters) +
                       ",\n  \"generator\": \"" + json_escape(gen.kind) +
                       "\",\n  \"seed\": " + std::to_string(seed) + "\n}\n";
    if (!write_file(json_path, json)) std::cerr << "could not write " << json_path << "\n";
  }
  return 0;
}
