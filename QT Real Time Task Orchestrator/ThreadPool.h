#ifndef THREADPOOL_H
#define THREADPOOL_H

#include "ThreadSafeQueue.h"
#include "Task.h"
#include "SchedulingStrategy.h"
#include <vector>
#include <thread>
#include <memory>
#include <atomic>
#include <functional>

template<typename TaskType>
class ThreadPool {
public:
    explicit ThreadPool(size_t num_threads)
        : stop_(false)
        , active_tasks_(0)
    {
        // יצירת threads
        workers_.reserve(num_threads);
        for (size_t i = 0; i < num_threads; ++i) {
            workers_.emplace_back([this] { this->workerThread(); });
        }
    }

    ~ThreadPool() {
        shutdown();
    }

    // מניעת העתקה
    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    // הוספת משימה
    void enqueue(TaskType task) {
        if (stop_) {
            throw std::runtime_error("ThreadPool is stopped");
        }
        task_queue_.push(std::move(task));
    }

    // כיבוי ה-pool
    void shutdown() {
        if (!stop_.exchange(true)) {
            task_queue_.shutdown();
            
            // המתנה לכל ה-threads
            for (auto& worker : workers_) {
                if (worker.joinable()) {
                    worker.join();
                }
            }
        }
    }

    // מספר המשימות הפעילות
    size_t getActiveTasks() const {
        return active_tasks_.load();
    }

    // מספר ה-threads
    size_t getThreadCount() const {
        return workers_.size();
    }

    // גודל תור המשימות
    size_t getQueueSize() const {
        return task_queue_.size();
    }

private:
    void workerThread() {
        while (!stop_) {
            try {
                auto task = task_queue_.pop();
                
                ++active_tasks_;
                
                // ביצוע המשימה
                if constexpr (std::is_invocable_v<TaskType>) {
                    task();
                } else {
                    task->execute();
                }
                
                --active_tasks_;
                
            } catch (const std::runtime_error&) {
                // התור נסגר
                break;
            } catch (...) {
                --active_tasks_;
                // שגיאה אחרת - ממשיכים
            }
        }
    }

    std::vector<std::thread> workers_;
    ThreadSafeQueue<TaskType> task_queue_;
    std::atomic<bool> stop_;
    std::atomic<size_t> active_tasks_;
};

#endif // THREADPOOL_H
