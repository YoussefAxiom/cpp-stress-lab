#include "stresslab/common.hpp"

#include <algorithm>

namespace stresslab {
namespace {

// A candidate only counts if it still fails the same way, so shrinking never
// wanders into a different bug (or into a case the generator would not produce).
bool still_fails(const ProgramSpec& brute, const ProgramSpec& fast,
                 const std::string& text, int timeout_ms, const std::string& fingerprint) {
  const CaseResult r = check_case(brute, fast, text, timeout_ms);
  return !r.ok && !r.environment_error && r.fingerprint() == fingerprint;
}

// Fallback for formats we cannot parse: delete lines or tokens, keeping the
// same failure. It cannot repair size fields, so it is only used when the
// generator format is unknown.
std::string shrink_units(const ProgramSpec& brute, const ProgramSpec& fast,
                         const std::string& input, int timeout_ms,
                         const std::string& fingerprint, int max_tries, ShrinkStats* stats) {
  std::string best = input;
  bool line_based = true;
  std::vector<std::string> units = split_units(best, &line_based);
  if (units.size() <= 1) return best;

  size_t chunk = std::max<size_t>(1, units.size() / 2);
  bool improved = true;
  while (improved && units.size() > 1) {
    improved = false;
    for (size_t start = 0; start + chunk <= units.size();) {
      std::vector<std::string> candidate(units);
      candidate.erase(candidate.begin() + static_cast<long>(start),
                      candidate.begin() + static_cast<long>(start + chunk));
      if (candidate.empty()) break;
      const std::string text = join_units(candidate, line_based);
      if (stats && stats->attempts >= max_tries) { stats->hit_cap = true; return best; }
      if (stats) stats->attempts++;
      if (still_fails(brute, fast, text, timeout_ms, fingerprint)) {
        units = candidate;
        best = text;
        improved = true;
        if (stats) stats->kept++;
      } else {
        start += chunk;
      }
    }
    if (chunk > 1) chunk /= 2;
  }
  return best;
}

}  // namespace

std::string shrink_input(const std::string& kind, const ProgramSpec& brute,
                         const ProgramSpec& fast, const std::string& input,
                         int timeout_ms, const std::string& fingerprint,
                         int max_tries, ShrinkStats* stats) {
  CaseData current;
  if (!parse_case(kind, input, &current)) {
    // The case does not match the generator's format (a custom generator, or a
    // hand-written input): unit deletion is all we can do without corrupting it.
    if (stats) stats->skipped = true;
    return shrink_units(brute, fast, input, timeout_ms, fingerprint, max_tries, stats);
  }

  // Structural shrinking: every candidate is rebuilt from the parsed data, so
  // the size field always matches the payload and the case stays valid.
  bool improved = true;
  while (improved) {
    improved = false;
    for (const CaseData& candidate : shrink_candidates(current)) {
      if (!case_is_valid(candidate)) continue;
      const std::string text = format_case(candidate);
      if (text.size() >= format_case(current).size()) continue;
      if (stats && stats->attempts >= max_tries) { stats->hit_cap = true; return format_case(current); }
      if (stats) stats->attempts++;
      if (still_fails(brute, fast, text, timeout_ms, fingerprint)) {
        current = candidate;
        improved = true;
        if (stats) stats->kept++;
        break;  // restart from the smaller case
      }
    }
  }
  return format_case(current);
}

}  // namespace stresslab
