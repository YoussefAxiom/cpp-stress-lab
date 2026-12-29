// The classic Kadane bug: starting the running sum at 0 looks fine until every
// number is negative, where the answer should be the largest (least negative)
// element but this prints 0.
#include <algorithm>
#include <iostream>
#include <vector>

int main() {
  int n = 0;
  if (!(std::cin >> n)) return 1;
  std::vector<long long> a(n);
  for (auto& x : a) std::cin >> x;

  long long best = 0, current = 0;
  for (int i = 0; i < n; ++i) {
    current = std::max(0LL, current + a[i]);
    best = std::max(best, current);
  }
  std::cout << best << '\n';
  return 0;
}
