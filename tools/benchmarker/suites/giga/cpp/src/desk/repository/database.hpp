#pragma once

#include "../domain/failure.hpp"
#include <string>
#include <string_view>
#include <vector>

namespace desk {
class Database {
    static std::string param(int n);
    static std::string param(std::string_view text);
    std::vector<std::string> query(const std::string& statement);

  public:
    template <class... Args> std::vector<std::string> execute(std::string_view sql, const Args&... args) {
        std::string statement(sql);
        (statement.append(param(args)), ...);
        return query(statement);
    }

    void control(const std::string& command);
};

int number(std::string_view word);
void written(const std::vector<std::string>& reply, std::string_view conflict, Failure error);
} // namespace desk
