#ifndef TASK_H
#define TASK_H

#include <string>
#include <functional>
#include <chrono>
#include <memory>

// Enum לא סקופד - נוח ל־switch ולקבועים
enum TaskType {
    COMPUTATION = 0,
    DATA_PROCESSING = 1,
    SENSOR_SIMULATION = 2,
    LOGGING = 3,
    NETWORK_IO = 4
};

enum class TaskStatus {
    PENDING,
    RUNNING,
    COMPLETED,
    FAILED
};

class Task {
public:
    using TaskFunction = std::function<void()>;
    using Clock = std::chrono::steady_clock;

    // הבנאי הקנוני - כל השאר מדלגים אליו
    Task(int id, TaskType type, int priority, TaskFunction func)
        : id_(id)
        , type_(type)
        , priority_(priority)
        , func_(std::move(func))
        , status_(TaskStatus::PENDING)
        , created_time_(Clock::now())
        , start_time_()
        , end_time_()
        , estimated_duration_(0)
    {
    }

    // (id, TaskType, func) - priority ברירת מחדל 0
    Task(int id, TaskType type, TaskFunction func)
        : Task(id, type, 0, std::move(func))
    {
    }

    // (id, TaskType, func, priority) - זה בדיוק מה שה־Scheduler והטסטים מנסים להשתמש בו
    Task(int id, TaskType type, TaskFunction func, int priority)
        : Task(id, type, priority, std::move(func))
    {
    }

    // ווריאנטים עם raw int כ־type - אם מישהו קורא עם int
    Task(int id, int raw_type, TaskFunction func)
        : Task(id, static_cast<TaskType>(raw_type), 0, std::move(func))
    {
    }

    Task(int id, int raw_type, TaskFunction func, int priority)
        : Task(id, static_cast<TaskType>(raw_type), priority, std::move(func))
    {
    }

    // אם יש קריאות בצורת (id, int, int, func) - גם נכסה
    Task(int id, int raw_type, int priority, TaskFunction func)
        : Task(id, static_cast<TaskType>(raw_type), priority, std::move(func))
    {
    }

    void execute() {
        if (!func_) {
            status_ = TaskStatus::FAILED;
            error_message_ = "Empty task function";
            return;
        }

        status_ = TaskStatus::RUNNING;
        start_time_ = Clock::now();

        try {
            func_();
            status_ = TaskStatus::COMPLETED;
        }
        catch (...) {
            status_ = TaskStatus::FAILED;
            error_message_ = "Task execution failed";
        }

        end_time_ = Clock::now();
    }

    int getId() const { return id_; }
    TaskType getType() const { return type_; }
    int getPriority() const { return priority_; }
    TaskStatus getStatus() const { return status_; }

    std::chrono::milliseconds getDuration() const {
        if (status_ == TaskStatus::COMPLETED || status_ == TaskStatus::FAILED) {
            return std::chrono::duration_cast<std::chrono::milliseconds>(end_time_ - start_time_);
        }
        return std::chrono::milliseconds(0);
    }

    std::chrono::milliseconds getWaitingTime() const {
        auto now = Clock::now();
        if (status_ == TaskStatus::PENDING || status_ == TaskStatus::RUNNING) {
            return std::chrono::duration_cast<std::chrono::milliseconds>(now - created_time_);
        }
        return std::chrono::duration_cast<std::chrono::milliseconds>(start_time_ - created_time_);
    }

    const std::string& getErrorMessage() const { return error_message_; }

    void setEstimatedDuration(std::chrono::milliseconds d) { estimated_duration_ = d; }
    std::chrono::milliseconds getEstimatedDuration() const { return estimated_duration_; }

private:
    int id_;
    TaskType type_;
    int priority_;
    TaskFunction func_;
    TaskStatus status_;
    std::string error_message_;

    Clock::time_point created_time_;
    Clock::time_point start_time_;
    Clock::time_point end_time_;
    std::chrono::milliseconds estimated_duration_;
};

using TaskPtr = std::shared_ptr<Task>;

#endif // TASK_H
