#include "stresslab/common.hpp"

#include <cstdio>

namespace stresslab {
namespace {

// xorshift64* - small, fast, reproducible from a seed.
unsigned long long next_rand(unsigned long long* state) {
  unsigned long long x = *state;
  x ^= x >> 12;
  x ^= x << 25;
  x ^= x >> 27;
  *state = x;
  return x * 0x2545F4914F6CDD1DULL;
}

long rand_in_range(unsigned long long* state, long lo, long hi) {
  if (hi <= lo) return lo;
  const unsigned long long span = static_cast<unsigned long long>(hi - lo) + 1ULL;
  return lo + static_cast<long>(next_rand(state) % span);
}

}  // namespace

std::string generate_input(const GeneratorConfig& cfg, unsigned long long* state) {
  std::string out;
  if (cfg.kind == "string") {
    const int n = static_cast<int>(rand_in_range(state, 1, cfg.max_n));
    out += std::to_string(n);
    out.push_back('\n');
    for (int i = 0; i < n; ++i) {
      const size_t idx = static_cast<size_t>(next_rand(state)) % cfg.alphabet.size();
      out.push_back(cfg.alphabet[idx]);
    }
    out.push_back('\n');
    return out;
  }

  if (cfg.kind == "array2d") {
    const int n = static_cast<int>(rand_in_range(state, 1, cfg.max_n));
    const int m = static_cast<int>(rand_in_range(state, 1, cfg.max_m));
    out += std::to_string(n) + " " + std::to_string(m) + "\n";
    for (int i = 0; i < n; ++i) {
      for (int j = 0; j < m; ++j) {
        if (j) out.push_back(' ');
        out += std::to_string(rand_in_range(state, cfg.min_val, cfg.max_val));
      }
      out.push_back('\n');
    }
    return out;
  }

  // "array": n on the first line, then n numbers.
  const int n = static_cast<int>(rand_in_range(state, 1, cfg.max_n));
  out += std::to_string(n) + "\n";
  for (int i = 0; i < n; ++i) {
    if (i) out.push_back(' ');
    out += std::to_string(rand_in_range(state, cfg.min_val, cfg.max_val));
  }
  out.push_back('\n');
  return out;
}

std::vector<std::string> split_units(const std::string& input, bool* is_line_based) {
  std::vector<std::string> lines;
  std::string cur;
  for (char c : input) {
    if (c == '\n') { lines.push_back(cur); cur.clear(); }
    else if (c != '\r') { cur.push_back(c); }
  }
  if (!cur.empty()) lines.push_back(cur);

  size_t non_empty = 0;
  for (const auto& l : lines) if (!l.empty()) ++non_empty;

  if (non_empty <= 1) {
    // Single line (or one meaningful line): shrink by whitespace tokens.
    if (is_line_based) *is_line_based = false;
    std::vector<std::string> tokens;
    std::string tok;
    for (char c : (lines.empty() ? std::string() : lines[0])) {
      if (c == ' ' || c == '\t') {
        if (!tok.empty()) { tokens.push_back(tok); tok.clear(); }
      } else {
        tok.push_back(c);
      }
    }
    if (!tok.empty()) tokens.push_back(tok);
    return tokens;
  }

  if (is_line_based) *is_line_based = true;
  return lines;
}

std::string join_units(const std::vector<std::string>& units, bool line_based) {
  std::string out;
  for (size_t i = 0; i < units.size(); ++i) {
    if (line_based) {
      if (i) out.push_back('\n');
      out += units[i];
    } else {
      if (i) out.push_back(' ');
      out += units[i];
    }
  }
  if (line_based) out.push_back('\n');
  return out;
}

}  // namespace stresslab
