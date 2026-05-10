#include "bank.hpp"
#include <iostream>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <num_accounts>\n";
        return 1;
    }

    int N = std::stoi(argv[1]);
    size_t mem_size = sizeof(Bank) + N * sizeof(Account);

    shm_unlink(SHM_NAME);
    int fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0666);
    ftruncate(fd, mem_size);

    void* ptr = mmap(nullptr, mem_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    Bank* bank = (Bank*)ptr;

    bank->size = N;
    bank->total_requests = 0;

    pthread_mutexattr_t m_attr;
    pthread_mutexattr_init(&m_attr);
    pthread_mutexattr_setpshared(&m_attr, PTHREAD_PROCESS_SHARED);
    pthread_mutex_init(&bank->lock, &m_attr);

    pthread_condattr_t c_attr;
    pthread_condattr_init(&c_attr);
    pthread_condattr_setpshared(&c_attr, PTHREAD_PROCESS_SHARED);
    pthread_cond_init(&bank->cond_requests, &c_attr);

    for (int i = 0; i < N; ++i) {
        bank->accounts[i].balance = 0;
        bank->accounts[i].min_balance = 0;
        bank->accounts[i].max_balance = 1000000;
        bank->accounts[i].frozen = false;
    }

    std::cout << "Bank initialized with " << N << " accounts.\n";
    munmap(ptr, mem_size);
    close(fd);
    return 0;
}
