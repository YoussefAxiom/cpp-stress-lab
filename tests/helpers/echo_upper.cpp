// Test helper: copies stdin to stdout in upper case.
#include <cctype>
#include <iostream>
#include <string>

int main() {
  std::string line;
  while (std::getline(std::cin, line)) {
    for (char& c : line) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    std::cout << line << '\n';
  }
  return 0;
}
