// Brute force: maximum sum of a non-empty contiguous subarray, O(n^2).
#include <algorithm>
#include <iostream>
#include <vector>

int main() {
  int n = 0;
  if (!(std::cin >> n)) {
    std::cerr << "expected an integer n on the first line\n";
    return 1;
  }
  if (n < 1 || n > 100000) {
    std::cerr << "n must be between 1 and 100000, got " << n << "\n";
    return 1;
  }
  std::vector<long long> a(n);
  for (auto& x : a) {
    if (!(std::cin >> x)) {
      std::cerr << "expected " << n << " numbers, the input ended early\n";
      return 1;
    }
  }

  long long best = a.empty() ? 0 : a[0];
  for (int i = 0; i < n; ++i) {
    long long sum = 0;
    for (int j = i; j < n; ++j) {
      sum += a[j];
      best = std::max(best, sum);
    }
  }
  std::cout << best << '\n';
  return 0;
}
