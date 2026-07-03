#include "ThreadPool.h"
#include <iostream>

ThreadPool::ThreadPool(size_t core_count,
                       size_t max_count,
                       std::chrono::seconds idle_timeout)
    : core_count_(core_count)
    , max_count_(max_count)
    , idle_timeout_(idle_timeout)
{
    if (core_count_ < 1) core_count_ = 1;
    if (max_count_ < core_count_) max_count_ = core_count_;
    if (max_count_ > 64) max_count_ = 64;

    // Start core threads
    for (size_t i = 0; i < core_count_; ++i) {
        addThread(true);
    }
}

ThreadPool::~ThreadPool()
{
    stop_ = true;
    cv_.notify_all();

    for (auto& t : core_threads_) {
        if (t.joinable()) t.join();
    }
    for (auto& t : extra_threads_) {
        if (t.joinable()) t.join();
    }
}

void ThreadPool::addThread(bool is_core)
{
    current_count_++;
    if (is_core) {
        core_threads_.emplace_back(&ThreadPool::workerLoop, this, true);
    } else {
        extra_threads_.emplace_back(&ThreadPool::workerLoop, this, false);
    }
}

void ThreadPool::workerLoop(bool is_core)
{
    while (!stop_) {
        std::function<void()> task;
        bool has_task = false;

        {
            std::unique_lock<std::mutex> lock(queue_mutex_);
            if (is_core) {
                // Core threads: wait indefinitely
                cv_.wait(lock, [this] {
                    return stop_ || !tasks_.empty();
                });
            } else {
                // Extra threads: wait with timeout, exit on timeout
                cv_.wait_for(lock, idle_timeout_, [this] {
                    return stop_ || !tasks_.empty();
                });
            }

            if (stop_) return;

            if (!tasks_.empty()) {
                task = std::move(tasks_.front());
                tasks_.pop();
                pending_count_--;
                has_task = true;
            } else if (!is_core) {
                // Extra thread timed out with no task, exit
                break;
            }
        }

        if (has_task) {
            running_count_++;
            try {
                task();
            } catch (const std::exception& e) {
                std::cerr << "[ThreadPool] task exception: " << e.what() << std::endl;
            }
            running_count_--;
        }
    }

    // Thread exiting, remove itself from extra_threads_
    if (!is_core) {
        current_count_--;
        std::lock_guard<std::mutex> lock(queue_mutex_);
        auto it = std::find_if(extra_threads_.begin(), extra_threads_.end(),
            [id = std::this_thread::get_id()](const std::thread& t) {
                return t.get_id() == id;
            });
        if (it != extra_threads_.end()) {
            it->detach();
            extra_threads_.erase(it);
        }
    }
}

void ThreadPool::adjustThreadCount()
{
    size_t pending = pending_count_.load();
    size_t current = current_count_.load();
    size_t running = running_count_.load();

    // If pending tasks > idle threads (current - running) and below max, add a thread
    if (pending > (current - running) && current < max_count_) {
        addThread(false);
    }
}
