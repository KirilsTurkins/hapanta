#include "core/exact.hpp"

#include <iostream>

using namespace hap::rt;
int main() try {
    std::string x, y;
    while (std::cin >> x >> y) {
        if (x == "choose" || x == "mul") {
            std::string z;
            std::cin >> z;
            if (x == "choose")
                std::cout << binomial(std::stoull(y), std::stoull(z)).str() << '\n';
            else
                std::cout << (Integer::parse(y) * Integer::parse(z)).str() << '\n';
            continue;
        }
        if (x == "factorial") {
            std::cout << factorial(std::stoull(y)).str() << '\n';
            continue;
        }
        if (x == "div") {
            std::string z;
            std::cin >> z;
            auto [q, r] = divide(Integer::parse(y), Integer::parse(z));
            std::cout << q.str() << ' ' << r.str() << '\n';
            continue;
        }
        const auto a = Exact::parse(x), b = Exact::parse(y);
        std::cout << a.str() << ' ' << b.str() << ' ' << (a + b).str() << ' ' << (a - b).str() << ' '
                  << (a * b).str() << ' ' << (a / b).str() << ' ' << (a < b) << '\n';
    }
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
