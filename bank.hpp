#pragma once
#include <pthread.h>

constexpr const char* SHM_NAME = "/transparent_bank";

struct Account {
    long long balance;
    long long min_balance;
    long long max_balance;
    bool frozen;
};

struct Bank {
    pthread_mutex_t lock;
    pthread_cond_t cond_requests; 

    int total_requests;          
    int size;
    Account accounts[];     
};
