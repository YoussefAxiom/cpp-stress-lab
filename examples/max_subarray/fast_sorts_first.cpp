// Wrong solution: sorts the array before running Kadane. Maximum subarray is
// order dependent, so sorting silently changes the answer on unsorted input.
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

  std::sort(a.begin(), a.end());
  long long best = a[0], current = a[0];
  for (int i = 1; i < n; ++i) {
    current = std::max(a[i], current + a[i]);
    best = std::max(best, current);
  }
  std::cout << best << '\n';
  return 0;
}
