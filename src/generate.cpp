#include "stresslab/common.hpp"

#include <cstdio>
#include <sstream>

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

InputKind kind_from_name(const std::string& name) {
  if (name == "array") return InputKind::kArray;
  if (name == "array2d") return InputKind::kArray2d;
  if (name == "string") return InputKind::kString;
  return InputKind::kUnknown;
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

int edge_case_count(const GeneratorConfig& cfg) {
  if (cfg.kind == "array") return 6;
  if (cfg.kind == "array2d") return 4;
  if (cfg.kind == "string") return 4;
  return 0;
}

std::string edge_case_input(const GeneratorConfig& cfg, int index) {
  if (cfg.kind == "array") {
    switch (index) {
      case 0: return "1\n" + std::to_string(cfg.min_val) + "\n";
      case 1: {  // all negative, every value at the floor
        std::string out = "4\n";
        for (int i = 0; i < 4; ++i) { if (i) out += " "; out += std::to_string(cfg.min_val); }
        return out + "\n";
      }
      case 2: return "3\n" + std::to_string(cfg.max_val) + " " + std::to_string(cfg.max_val) +
                     " " + std::to_string(cfg.max_val) + "\n";
      case 3: {  // sorted ascending
        std::string out = "5\n-2 -1 0 1 2\n";
        return out;
      }
      case 4: return "5\n2 1 0 -1 -2\n";  // sorted descending
      case 5: {  // maximum size, every value at the ceiling
        const int n = cfg.max_n;
        std::string out = std::to_string(n) + "\n";
        for (int i = 0; i < n; ++i) { if (i) out += " "; out += std::to_string(cfg.max_val); }
        return out + "\n";
      }
      default: break;
    }
  } else if (cfg.kind == "array2d") {
    switch (index) {
      case 0: return "1 1\n" + std::to_string(cfg.min_val) + "\n";
      case 1: return "1 " + std::to_string(cfg.max_m) + "\n" + std::string("0 ") + "\n";
      case 2: {  // a single column
        std::string out = std::to_string(cfg.max_n) + " 1\n";
        for (int i = 0; i < cfg.max_n; ++i) out += std::to_string(cfg.min_val) + "\n";
        return out;
      }
      case 3: {  // a single row at the maximum width
        std::string out = "1 " + std::to_string(cfg.max_m) + "\n";
        for (int j = 0; j < cfg.max_m; ++j) { if (j) out += " "; out += std::to_string(cfg.max_val); }
        return out + "\n";
      }
      default: break;
    }
  } else if (cfg.kind == "string") {
    switch (index) {
      case 0: return "1\n" + std::string(1, cfg.alphabet[0]) + "\n";
      case 1: return "4\n" + std::string(4, cfg.alphabet[0]) + "\n";
      case 2: return std::to_string(cfg.max_n) + "\n" +
                     std::string(static_cast<size_t>(cfg.max_n), cfg.alphabet[0]) + "\n";
      case 3: {  // alternating characters
        std::string payload;
        for (int i = 0; i < cfg.max_n; ++i) payload.push_back(cfg.alphabet[i % cfg.alphabet.size()]);
        return std::to_string(cfg.max_n) + "\n" + payload + "\n";
      }
      default: break;
    }
  }
  return generate_input(cfg, nullptr);
}

bool case_is_valid(const CaseData& data) {
  switch (data.kind) {
    case InputKind::kArray:
      return data.n >= 1 && static_cast<int>(data.values.size()) == data.n;
    case InputKind::kArray2d:
      return data.n >= 1 && data.m >= 1 &&
             static_cast<int>(data.values.size()) == data.n * data.m;
    case InputKind::kString:
      return data.n >= 1 && static_cast<int>(data.text.size()) == data.n;
    case InputKind::kUnknown:
      return false;
  }
  return false;
}

bool parse_case(const std::string& kind, const std::string& input, CaseData* out) {
  const InputKind k = kind_from_name(kind);
  if (k == InputKind::kUnknown) return false;

  std::vector<std::string> lines;
  std::string cur;
  for (char c : input) {
    if (c == '\n') { lines.push_back(cur); cur.clear(); }
    else if (c != '\r') { cur.push_back(c); }
  }
  if (!cur.empty()) lines.push_back(cur);
  if (lines.empty()) return false;

  std::istringstream head(lines[0]);
  CaseData data;
  data.kind = k;

  if (k == InputKind::kArray) {
    long long n = 0;
    if (!(head >> n) || n < 1) return false;
    data.n = static_cast<int>(n);
    for (size_t i = 1; i < lines.size(); ++i) {
      std::istringstream row(lines[i]);
      long long value = 0;
      while (row >> value) data.values.push_back(value);
    }
    if (static_cast<int>(data.values.size()) != data.n) return false;
  } else if (k == InputKind::kArray2d) {
    long long n = 0, m = 0;
    if (!(head >> n >> m) || n < 1 || m < 1) return false;
    data.n = static_cast<int>(n);
    data.m = static_cast<int>(m);
    for (size_t i = 1; i < lines.size(); ++i) {
      std::istringstream row(lines[i]);
      long long value = 0;
      while (row >> value) data.values.push_back(value);
    }
    if (static_cast<int>(data.values.size()) != data.n * data.m) return false;
  } else {  // string
    long long n = 0;
    if (!(head >> n) || n < 1) return false;
    data.n = static_cast<int>(n);
    std::string payload;
    for (size_t i = 1; i < lines.size(); ++i) payload += lines[i];
    if (static_cast<int>(payload.size()) != data.n) return false;
    data.text = payload;
  }

  if (!case_is_valid(data)) return false;
  *out = data;
  return true;
}

std::string format_case(const CaseData& data) {
  std::string out;
  if (data.kind == InputKind::kArray) {
    out += std::to_string(data.n);
    out.push_back('\n');
    for (int i = 0; i < data.n; ++i) {
      if (i) out.push_back(' ');
      out += std::to_string(data.values[static_cast<size_t>(i)]);
    }
    out.push_back('\n');
    return out;
  }
  if (data.kind == InputKind::kArray2d) {
    out += std::to_string(data.n) + " " + std::to_string(data.m) + "\n";
    for (int i = 0; i < data.n; ++i) {
      for (int j = 0; j < data.m; ++j) {
        if (j) out.push_back(' ');
        out += std::to_string(data.values[static_cast<size_t>(i * data.m + j)]);
      }
      out.push_back('\n');
    }
    return out;
  }
  if (data.kind == InputKind::kString) {
    out += std::to_string(data.n);
    out.push_back('\n');
    out += data.text;
    out.push_back('\n');
  }
  return out;
}

std::vector<CaseData> shrink_candidates(const CaseData& data) {
  std::vector<CaseData> out;

  if (data.kind == InputKind::kArray) {
    const int n = data.n;
    // Drop a prefix, a suffix, then every single element.
    for (int keep = n / 2; keep >= 1; keep /= 2) {
      CaseData front = data;
      front.values.assign(data.values.begin(), data.values.begin() + keep);
      front.n = keep;
      out.push_back(front);

      CaseData back = data;
      back.values.assign(data.values.end() - keep, data.values.end());
      back.n = keep;
      out.push_back(back);
    }
    for (int i = 0; i < n; ++i) {
      CaseData without = data;
      without.values.erase(without.values.begin() + i);
      without.n = n - 1;
      out.push_back(without);
    }
  } else if (data.kind == InputKind::kArray2d) {
    const int n = data.n, m = data.m;
    for (int keep_rows = n / 2; keep_rows >= 1; keep_rows /= 2) {
      CaseData few = data;
      few.values.assign(data.values.begin(), data.values.begin() + static_cast<std::ptrdiff_t>(keep_rows) * m);
      few.n = keep_rows;
      out.push_back(few);
    }
    for (int keep_cols = m / 2; keep_cols >= 1; keep_cols /= 2) {
      CaseData narrow = data;
      narrow.values.clear();
      for (int i = 0; i < n; ++i)
        for (int j = 0; j < keep_cols; ++j)
          narrow.values.push_back(data.values[static_cast<size_t>(static_cast<std::ptrdiff_t>(i) * m + j)]);
      narrow.m = keep_cols;
      out.push_back(narrow);
    }
    if (n > 1) {
      for (int i = 0; i < n; ++i) {
        CaseData without = data;
        without.values.erase(without.values.begin() + static_cast<std::ptrdiff_t>(i) * m,
                             without.values.begin() + static_cast<std::ptrdiff_t>(i + 1) * m);
        without.n = n - 1;
        out.push_back(without);
      }
    }
    if (m > 1) {
      for (int j = 0; j < m; ++j) {
        CaseData without = data;
        without.values.clear();
        for (int i = 0; i < n; ++i)
          for (int k = 0; k < m; ++k)
            if (k != j) without.values.push_back(data.values[static_cast<size_t>(i * m + k)]);
        without.m = m - 1;
        out.push_back(without);
      }
    }
  } else if (data.kind == InputKind::kString) {
    const int n = data.n;
    for (int keep = n / 2; keep >= 1; keep /= 2) {
      CaseData front = data;
      front.text = data.text.substr(0, static_cast<size_t>(keep));
      front.n = keep;
      out.push_back(front);

      CaseData back = data;
      back.text = data.text.substr(data.text.size() - static_cast<size_t>(keep));
      back.n = keep;
      out.push_back(back);
    }
    for (int i = 0; i < n; ++i) {
      CaseData without = data;
      without.text = data.text;
      without.text.erase(without.text.begin() + i);
      without.n = n - 1;
      out.push_back(without);
    }
  }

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
