#ifndef SCHEDULER_H
#define SCHEDULER_H

#include "ThreadPool.h"
#include "Task.h"
#include "SchedulingStrategy.h"
#include <memory>
#include <vector>
#include <mutex>

class Scheduler {
public:
    Scheduler(size_t num_threads, std::unique_ptr<SchedulingStrategy> strategy)
        : thread_pool_(std::make_unique<ThreadPool<TaskPtr>>(num_threads))
        , strategy_(std::move(strategy))
        , next_task_id_(0)
    {}

    // הוספת משימה
    int addTask(TaskType type, Task::TaskFunction func, int priority = 0, 
                std::chrono::milliseconds estimated_duration = std::chrono::milliseconds(100)) {
        std::lock_guard<std::mutex> lock(mutex_);
        
        int task_id = next_task_id_++;
        auto task = std::make_shared<Task>(task_id, type, std::move(func), priority);
        task->setEstimatedDuration(estimated_duration);
        
        pending_tasks_.push_back(task);
        return task_id;
    }

    // עיבוד כל המשימות בהמתנה לפי האסטרטגיה
    void processPendingTasks() {
        std::vector<TaskPtr> tasks_to_process;
        
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (pending_tasks_.empty()) {
                return;
            }
            
            // מיון לפי האסטרטגיה
            strategy_->sortTasks(pending_tasks_);
            
            // העברה ל-thread pool
            tasks_to_process = std::move(pending_tasks_);
            pending_tasks_.clear();
        }
        
        // הוספה ל-thread pool
        for (auto& task : tasks_to_process) {
            thread_pool_->enqueue(task);
            
            std::lock_guard<std::mutex> lock(mutex_);
            active_tasks_.push_back(task);
        }
    }

    // שינוי אסטרטגיה (Strategy Pattern)
    void setStrategy(std::unique_ptr<SchedulingStrategy> strategy) {
        std::lock_guard<std::mutex> lock(mutex_);
        strategy_ = std::move(strategy);
    }

    std::string getCurrentStrategyName() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return strategy_ ? strategy_->getName() : "None";
    }

    // סטטיסטיקות
    size_t getActiveTasks() const {
        return thread_pool_->getActiveTasks();
    }

    size_t getPendingTasks() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return pending_tasks_.size();
    }

    size_t getThreadCount() const {
        return thread_pool_->getThreadCount();
    }

    // קבלת רשימת משימות פעילות
    std::vector<TaskPtr> getActiveTasksCopy() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return active_tasks_;
    }

    // ניקוי משימות שהסתיימו
    void cleanupCompletedTasks() {
        std::lock_guard<std::mutex> lock(mutex_);
        
        // שימוש ב-STL algorithm - remove_if
        active_tasks_.erase(
            std::remove_if(active_tasks_.begin(), active_tasks_.end(),
                [](const TaskPtr& task) {
                    return task->getStatus() == TaskStatus::COMPLETED ||
                           task->getStatus() == TaskStatus::FAILED;
                }),
            active_tasks_.end()
        );
    }

    void shutdown() {
        thread_pool_->shutdown();
    }

private:
    std::unique_ptr<ThreadPool<TaskPtr>> thread_pool_;
    std::unique_ptr<SchedulingStrategy> strategy_;
    std::vector<TaskPtr> pending_tasks_;
    std::vector<TaskPtr> active_tasks_;
    mutable std::mutex mutex_;
    int next_task_id_;
};

#endif // SCHEDULER_H
