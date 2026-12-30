#include "../controller/ticket_controller.hpp"
#include "../api/server.hpp"
#include "../repository/database.hpp"
#include "../security/tokens.hpp"
#include "../service/sessions.hpp"
#include "../service/workflow.hpp"
#include "settings.hpp"
#include <exception>
#include <iostream>

int main(int argc, char** argv) {
    if (argc != 3)
        return 1;
    try {
        std::ios::sync_with_stdio(false);
        desk::Database db;
        desk::Tokens tokens(argv[1]);
        desk::Sessions sessions(db, argv[2], tokens);
        desk::Workflow workflow(db);
        desk::TicketController tickets(tokens, sessions, workflow);
        return desk::serve(tickets, tokens, desk::watchLimit());
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
