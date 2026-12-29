#include "stresslab/common.hpp"

#include <algorithm>

namespace stresslab {

namespace {
// A candidate only counts if it still fails the same way, so shrinking never
// wanders into a different bug (or an invalid input that just crashes).
bool still_fails(const ProgramSpec& brute, const ProgramSpec& fast,
                 const std::string& text, int timeout_ms, const std::string& reason) {
  const CaseResult r = check_case(brute, fast, text, timeout_ms);
  return !r.ok && r.reason == reason;
}
}  // namespace

std::string shrink_input(const ProgramSpec& brute, const ProgramSpec& fast,
                         const std::string& input, int timeout_ms,
                         const std::string& reason, ShrinkStats* stats) {
  std::string best = input;
  bool line_based = true;
  std::vector<std::string> units = split_units(best, &line_based);
  if (units.size() <= 1 && line_based) return best;

  // Try deleting ever smaller chunks, restarting after every success.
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
      if (stats) stats->attempts++;
      if (still_fails(brute, fast, text, timeout_ms, reason)) {
        units = candidate;
        best = text;
        improved = true;
        if (stats) stats->kept++;
        // stay at the same start: the next chunk moved into this slot
      } else {
        start += chunk;
      }
    }
    if (chunk > 1) chunk /= 2;
  }

  // Last pass: single-unit deletion.
  if (units.size() > 1) {
    for (size_t i = 0; i < units.size();) {
      std::vector<std::string> candidate(units);
      candidate.erase(candidate.begin() + static_cast<long>(i));
      if (candidate.empty()) break;
      const std::string text = join_units(candidate, line_based);
      if (stats) stats->attempts++;
      if (still_fails(brute, fast, text, timeout_ms, reason)) {
        units = candidate;
        best = text;
        if (stats) stats->kept++;
      } else {
        ++i;
      }
    }
  }
  return best;
}

}  // namespace stresslab
