#include "colors.hpp"

#include <arpa/inet.h>
#include <iostream>
#include <string>
#include <sys/socket.h>
#include <unistd.h>

void print_help() {
    std::cout << "Commands:\n"
              << "  help\n"
              << "  show all\n"
              << "  get balance <A>     | balance <A>\n"
              << "  get min <A>         | min_limit <A>\n"
              << "  get max <A>         | max_limit <A>\n"
              << "  get frozen <A>      | frozen <A>\n"
              << "  freeze <A>\n"
              << "  unfreeze <A>\n"
              << "  transfer <A> <B> <X>\n"
              << "  add_all <X>\n"
              << "  shutdown\n"
              << "  exit\n";
}

int main() {
    std::cout << GREEN << "Transparent Bank Client Started. Type 'help' for commands."
              << RESET << std::endl;

    while (true) {
        std::cout << YELLOW << "bank> " << RESET;

        std::string cmd;
        std::getline(std::cin, cmd);

        if (cmd == "exit" || cmd.empty()) {
            break;
        }

        if (cmd == "help") {
            print_help();
            continue;
        }

        int sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock == -1) {
            std::cerr << RED << "Socket error" << RESET << std::endl;
            continue;
        }

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(5555);
        addr.sin_addr.s_addr = inet_addr("127.0.0.1");

        if (connect(sock, (sockaddr*)&addr, sizeof(addr)) < 0) {
            std::cerr << RED << "Server offline" << RESET << std::endl;
            close(sock);
            continue;
        }

        write(sock, cmd.c_str(), cmd.size());

        char buf[4096] = {0};
        int n = read(sock, buf, sizeof(buf) - 1);

        if (n > 0) {
            std::cout << GREEN << buf << RESET << std::endl;
        } else {
            std::cout << RED << "No response from server" << RESET << std::endl;
        }

        close(sock);

        if (cmd == "shutdown") {
            break;
        }
    }

    return 0;
}
