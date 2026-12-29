// The classic Kadane bug: starting the running sum at 0 looks fine until every
// number is negative, where the answer should be the largest (least negative)
// element but this prints 0.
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

  long long best = 0, current = 0;
  for (int i = 0; i < n; ++i) {
    current = std::max(0LL, current + a[i]);
    best = std::max(best, current);
  }
  std::cout << best << '\n';
  return 0;
}
