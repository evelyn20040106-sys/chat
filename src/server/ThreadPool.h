#ifndef THREADPOOL_H
#define THREADPOOL_H

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

// Dynamic thread pool: adjusts thread count based on workload
class ThreadPool {
public:
    // core_count: minimum number of threads to keep alive
    // max_count:  maximum number of threads allowed
    // idle_timeout: how long an extra thread idles before being recycled (seconds)
    explicit ThreadPool(size_t core_count = 4,
                        size_t max_count = 16,
                        std::chrono::seconds idle_timeout = std::chrono::seconds(60));
    ~ThreadPool();

    // Disable copy
    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    // Submit a task, returns std::future to retrieve the result
    template <typename F, typename... Args>
    auto enqueue(F&& f, Args&&... args)
        -> std::future<typename std::invoke_result_t<F, Args...>>;

    // Get current thread count
    size_t threadCount() const { return current_count_.load(); }

    // Get pending task count
    size_t pendingCount() const { return pending_count_.load(); }

private:
    void workerLoop(bool is_core);
    void adjustThreadCount();
    void addThread(bool is_core);

    // Core threads (no timeout) and extra threads
    std::vector<std::thread> core_threads_;
    std::vector<std::thread> extra_threads_;

    // Task queue
    std::queue<std::function<void()>> tasks_;
    mutable std::mutex queue_mutex_;
    std::condition_variable cv_;

    // Control flags
    std::atomic<bool> stop_{false};
    std::atomic<size_t> current_count_{0};
    std::atomic<size_t> pending_count_{0};
    std::atomic<size_t> running_count_{0};

    size_t core_count_;
    size_t max_count_;
    std::chrono::seconds idle_timeout_;
};

template <typename F, typename... Args>
auto ThreadPool::enqueue(F&& f, Args&&... args)
    -> std::future<typename std::invoke_result_t<F, Args...>>
{
    using return_type = typename std::invoke_result_t<F, Args...>;

    auto task = std::make_shared<std::packaged_task<return_type()>>(
        std::bind(std::forward<F>(f), std::forward<Args>(args)...)
    );

    std::future<return_type> result = task->get_future();
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        if (stop_) {
            throw std::runtime_error("enqueue on stopped ThreadPool");
        }
        tasks_.emplace([task]() { (*task)(); });
        pending_count_++;
    }
    cv_.notify_one();
    adjustThreadCount();
    return result;
}

#endif // THREADPOOL_H
