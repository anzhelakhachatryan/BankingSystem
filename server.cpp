#include "bank.hpp"
#include "thread_pool.hpp"
#include "colors.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <netinet/in.h>
#include <pthread.h>
#include <sstream>
#include <string>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

bool server_running = true;
int server_fd = -1;

bool valid_account(Bank* bank, int a) {
    return a >= 0 && a < bank->size;
}

void print_help(std::stringstream& out) {
    out << "Commands:\n"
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
        << "  shutdown";
}

void* monitor_thread(void* arg) {
    Bank* bank = (Bank*)arg;

    while (server_running) {
        pthread_mutex_lock(&bank->lock);
        pthread_cond_wait(&bank->cond_requests, &bank->lock);

        if (bank->total_requests % 5 == 0 && bank->total_requests > 0) {
            std::cout << BLUE << "[MONITOR] Requests handled: "
                      << bank->total_requests << RESET << std::endl;
        }

        pthread_mutex_unlock(&bank->lock);
    }

    return nullptr;
}

std::string process_command(Bank* bank, const std::string& line) {
    std::istringstream iss(line);
    std::string cmd;
    iss >> cmd;

    std::stringstream out;

    if (cmd.empty()) {
        return "Error: empty command";
    }

    pthread_mutex_lock(&bank->lock);

    if (cmd == "help") {
        print_help(out);
    }
    else if (cmd == "shutdown") {
        out << "Server shutting down...";
        server_running = false;
        if (server_fd != -1) {
            shutdown(server_fd, SHUT_RDWR);
        }
        pthread_cond_broadcast(&bank->cond_requests);
    }
    else if (cmd == "show") {
        std::string sub;
        if (!(iss >> sub) || sub != "all") {
            out << "Error: usage: show all";
        } else {
            for (int i = 0; i < bank->size; ++i) {
                out << "[" << i << "] "
                    << "balance=" << bank->accounts[i].balance
                    << " min=" << bank->accounts[i].min_balance
                    << " max=" << bank->accounts[i].max_balance
                    << " frozen=" << (bank->accounts[i].frozen ? "yes" : "no")
                    << "\n";
            }
        }
    }
    else if (cmd == "get") {
        std::string type;
        int a;

        if (!(iss >> type >> a)) {
            out << "Error: usage: get balance|min|max|frozen <A>";
        } else if (!valid_account(bank, a)) {
            out << "Error: invalid account";
        } else if (type == "balance") {
            out << "Balance of " << a << ": " << bank->accounts[a].balance;
        } else if (type == "min") {
            out << "Min limit of " << a << ": " << bank->accounts[a].min_balance;
        } else if (type == "max") {
            out << "Max limit of " << a << ": " << bank->accounts[a].max_balance;
        } else if (type == "frozen") {
            out << "Account " << a << " is "
                << (bank->accounts[a].frozen ? "FROZEN" : "ACTIVE");
        } else {
            out << "Error: unknown get command";
        }
    }
    else if (cmd == "balance" || cmd == "min_limit" || cmd == "max_limit" || cmd == "frozen") {
        int a;

        if (!(iss >> a)) {
            out << "Error: missing account number";
        } else if (!valid_account(bank, a)) {
            out << "Error: invalid account";
        } else if (cmd == "balance") {
            out << "Balance of " << a << ": " << bank->accounts[a].balance;
        } else if (cmd == "min_limit") {
            out << "Min limit of " << a << ": " << bank->accounts[a].min_balance;
        } else if (cmd == "max_limit") {
            out << "Max limit of " << a << ": " << bank->accounts[a].max_balance;
        } else {
            out << "Account " << a << " is "
                << (bank->accounts[a].frozen ? "FROZEN" : "ACTIVE");
        }
    }
    else if (cmd == "freeze" || cmd == "unfreeze") {
        int a;

        if (!(iss >> a)) {
            out << "Error: missing account number";
        } else if (!valid_account(bank, a)) {
            out << "Error: invalid account";
        } else if (cmd == "freeze") {
            bank->accounts[a].frozen = true;
            out << "Account " << a << " frozen";
        } else {
            bank->accounts[a].frozen = false;
            out << "Account " << a << " unfrozen";
        }
    }
    else if (cmd == "transfer") {
        int a, b;
        long long x;

        if (!(iss >> a >> b >> x)) {
            out << "Error: usage: transfer <A> <B> <X>";
        } else if (!valid_account(bank, a) || !valid_account(bank, b)) {
            out << "Error: invalid account";
        } else if (a == b) {
            out << "Error: accounts must be different";
        } else if (x <= 0) {
            out << "Error: amount must be positive";
        } else if (bank->accounts[a].frozen || bank->accounts[b].frozen) {
            out << "Error: account is frozen";
        } else if (bank->accounts[a].balance - x < bank->accounts[a].min_balance) {
            out << "Error: source account min limit exceeded";
        } else if (bank->accounts[b].balance + x > bank->accounts[b].max_balance) {
            out << "Error: target account max limit exceeded";
        } else {
            bank->accounts[a].balance -= x;
            bank->accounts[b].balance += x;
            out << "Transfer OK";
        }
    }
    else if (cmd == "add_all") {
        long long x;

        if (!(iss >> x)) {
            out << "Error: usage: add_all <X>";
        } else {
            bool ok = true;

            for (int i = 0; i < bank->size; ++i) {
                long long new_balance = bank->accounts[i].balance + x;

                if (bank->accounts[i].frozen ||
                    new_balance < bank->accounts[i].min_balance ||
                    new_balance > bank->accounts[i].max_balance) {
                    ok = false;
                    break;
                }
            }

            if (!ok) {
                out << "Error: restrictions violated";
            } else {
                for (int i = 0; i < bank->size; ++i) {
                    bank->accounts[i].balance += x;
                }
                out << "add_all OK";
            }
        }
    }
    else {
        out << "Error: unknown command. Type help";
    }

    bank->total_requests++;
    if (bank->total_requests % 5 == 0 || !server_running) {
        pthread_cond_broadcast(&bank->cond_requests);
    }

    pthread_mutex_unlock(&bank->lock);

    return out.str();
}

void handle_client(int client_fd, Bank* bank) {
    char buffer[1024] = {0};
    int n = read(client_fd, buffer, sizeof(buffer) - 1);

    if (n <= 0) {
        close(client_fd);
        return;
    }

    std::string response = process_command(bank, buffer);
    write(client_fd, response.c_str(), response.size());
    close(client_fd);
}

int main() {
    int fd = shm_open(SHM_NAME, O_RDWR, 0);
    if (fd == -1) {
        std::cerr << RED << "Error: bank is not initialized. Run ./shm_init <N> first." << RESET << std::endl;
        return 1;
    }

    struct stat st;
    if (fstat(fd, &st) == -1) {
        std::cerr << RED << "Error: fstat failed" << RESET << std::endl;
        close(fd);
        return 1;
    }

    void* ptr = mmap(nullptr, st.st_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (ptr == MAP_FAILED) {
        std::cerr << RED << "Error: mmap failed" << RESET << std::endl;
        close(fd);
        return 1;
    }

    Bank* bank = (Bank*)ptr;

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1) {
        std::cerr << RED << "Error: socket failed" << RESET << std::endl;
        munmap(ptr, st.st_size);
        close(fd);
        return 1;
    }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(5555);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(server_fd, (sockaddr*)&addr, sizeof(addr)) == -1) {
        std::cerr << RED << "Error: bind failed: " << strerror(errno) << RESET << std::endl;
        close(server_fd);
        munmap(ptr, st.st_size);
        close(fd);
        return 1;
    }

    if (listen(server_fd, 10) == -1) {
        std::cerr << RED << "Error: listen failed" << RESET << std::endl;
        close(server_fd);
        munmap(ptr, st.st_size);
        close(fd);
        return 1;
    }

    pthread_t mon;
    pthread_create(&mon, nullptr, monitor_thread, bank);

    ThreadPool pool(4);
    std::cout << GREEN << "Server listening on 5555..." << RESET << std::endl;

    while (server_running) {
        int client = accept(server_fd, nullptr, nullptr);
        if (client < 0) {
            if (!server_running) break;
            continue;
        }
        pool.enqueue([client, bank]() { handle_client(client, bank); });
    }

    pthread_cond_broadcast(&bank->cond_requests);
    pthread_join(mon, nullptr);

    close(server_fd);
    munmap(ptr, st.st_size);
    close(fd);

    return 0;
}
