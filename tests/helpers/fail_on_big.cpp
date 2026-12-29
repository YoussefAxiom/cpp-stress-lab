// Test helper: behaves like echo_upper but prints "overflow" instead of the
// line whenever the input contains a number greater than 5. Used to prove the
// shrinker keeps a failure alive while making the input smaller.
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>

int main() {
  std::string line;
  bool big = false;
  std::string all;
  while (std::getline(std::cin, line)) {
    all += line;
    all.push_back('\n');
    std::istringstream words(line);
    std::string word;
    while (words >> word) {
      char* end = nullptr;
      const long v = std::strtol(word.c_str(), &end, 10);
      if (end != word.c_str() && *end == '\0' && v > 5) big = true;
    }
  }
  if (big) {
    std::cout << "overflow\n";
    return 0;
  }
  for (char c : all) std::cout << static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return 0;
}
