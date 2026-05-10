
#pragma once
#include <pthread.h>
#include <queue>
#include <functional>

class ThreadPool {
public:
    ThreadPool(int n);
    ~ThreadPool();

    void enqueue(std::function<void()> job);

private:
    static void* worker(void* arg);
    void run();

    pthread_t* threads;
    int thread_count;

    std::queue<std::function<void()>> jobs;

    pthread_mutex_t mutex;
    pthread_cond_t cond;
    bool stop;
};
