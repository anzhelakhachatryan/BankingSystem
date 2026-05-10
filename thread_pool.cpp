
#include "thread_pool.hpp"

ThreadPool::ThreadPool(int n) {
    thread_count = n;
    threads = new pthread_t[n];

    pthread_mutex_init(&mutex, nullptr);
    pthread_cond_init(&cond, nullptr);
    stop = false;

    for (int i = 0; i < n; ++i)
        pthread_create(&threads[i], nullptr, worker, this);
}

ThreadPool::~ThreadPool() {
    pthread_mutex_lock(&mutex);
    stop = true;
    pthread_cond_broadcast(&cond);
    pthread_mutex_unlock(&mutex);

    for (int i = 0; i < thread_count; ++i)
        pthread_join(threads[i], nullptr);

    delete[] threads;

    pthread_mutex_destroy(&mutex);
    pthread_cond_destroy(&cond);
}

void ThreadPool::enqueue(std::function<void()> job) {
    pthread_mutex_lock(&mutex);
    jobs.push(job);
    pthread_cond_signal(&cond);
    pthread_mutex_unlock(&mutex);
}

void* ThreadPool::worker(void* arg) {
    ((ThreadPool*)arg)->run();
    return nullptr;
}

void ThreadPool::run() {
    while (true) {
        pthread_mutex_lock(&mutex);

        while (jobs.empty() && !stop)
            pthread_cond_wait(&cond, &mutex);

        if (stop) {
            pthread_mutex_unlock(&mutex);
            return;
        }

        auto job = jobs.front();
        jobs.pop();

        pthread_mutex_unlock(&mutex);

        job();
    }
}
