// Test helper: writes more than the output cap so the runner must cut it off.
#include <cstdio>

int main() {
  const char block[] = "0123456789abcdef";
  for (long i = 0; i < 200000; ++i) fwrite(block, 1, sizeof(block) - 1, stdout);
  return 0;
}
