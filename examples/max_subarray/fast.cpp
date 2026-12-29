// Correct solution: Kadane's algorithm, O(n).
#include <algorithm>
#include <iostream>
#include <vector>

int main() {
  int n = 0;
  if (!(std::cin >> n)) return 1;
  std::vector<long long> a(n);
  for (auto& x : a) std::cin >> x;

  long long best = a[0], current = a[0];
  for (int i = 1; i < n; ++i) {
    current = std::max(a[i], current + a[i]);
    best = std::max(best, current);
  }
  std::cout << best << '\n';
  return 0;
}
