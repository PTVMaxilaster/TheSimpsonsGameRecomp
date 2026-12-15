#include <expected>
#include <string>
#include <vector>

int main() {
    std::vector<int> values{2, 3, 5, 7};
    std::expected<std::string, int> result{std::string("PS4 C++23")};
    return values.size() == 4 && result.has_value() && result->size() == 9 ? 0 : 1;
}
