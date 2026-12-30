#include "database.hpp"
#include <charconv>
#include <format>
#include <iostream>
#include <sstream>
#include <utility>

namespace desk {
std::string Database::param(int n) {
    return std::format("\ti{}", n);
}
std::string Database::param(std::string_view text) {
    return std::format("\ts{}", text);
}

int number(std::string_view word) {
    int n;
    auto last = word.data() + word.size();
    auto [p, ec] = std::from_chars(word.data(), last, n);
    if (ec != std::errc{} || p != last)
        throw Failure::storage;
    return n;
}
void written(const std::vector<std::string>& reply, std::string_view conflict, Failure error) {
    if (reply[0] == conflict)
        throw error;
    if (reply[0] != "OK")
        throw Failure::storage;
}

std::vector<std::string> Database::query(const std::string& statement) {
    std::cout << statement << std::endl;
    std::string line;
    if (!std::getline(std::cin, line) || line.empty() || line == "FAIL")
        throw Failure::storage;
    std::istringstream input(std::move(line));
    std::vector<std::string> result;
    for (std::string field; std::getline(input, field, '\t');)
        result.push_back(std::move(field));
    return result;
}

void Database::control(const std::string& command) {
    if (query(command)[0] != "OK")
        throw Failure::storage;
}
} // namespace desk
