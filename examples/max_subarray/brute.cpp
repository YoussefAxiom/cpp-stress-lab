// Brute force: maximum sum of a non-empty contiguous subarray, O(n^2).
#include <algorithm>
#include <iostream>
#include <vector>

int main() {
  int n = 0;
  if (!(std::cin >> n)) return 1;
  std::vector<long long> a(n);
  for (auto& x : a) std::cin >> x;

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
