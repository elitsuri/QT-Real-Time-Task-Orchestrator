#ifndef PROCESSINFO_H
#define PROCESSINFO_H

#include <string>
#include <chrono>
#include <memory>
#include <cstdint>

#include <QProcess>
#include <QLocalSocket>
#include <QString>

struct ProcessStatistics {
    std::size_t active_threads = 0;
    std::size_t pending_tasks = 0;
    std::size_t completed_tasks = 0;
    std::size_t failed_tasks = 0;
    double cpu_usage = 0.0;
    double avg_task_duration_ms = 0.0;
    std::chrono::milliseconds uptime{ 0 };
};

namespace IPCProtocol {

    enum class MessageType : std::uint8_t {
        START_WORKER = 1,
        STOP_WORKER = 2,
        ADD_TASK = 3,
        CHANGE_STRATEGY = 4,
        REQUEST_STATUS = 5,
        KEEP_ALIVE = 6,

        WORKER_READY = 10,
        STATUS_UPDATE = 11,
        TASK_COMPLETED = 12,
        TASK_FAILED = 13,
        ERROR = 14,
        KEEP_ALIVE_ACK = 15
    };

    struct Message {
        MessageType type;
        std::uint32_t payload_size;
    };

    struct AddTaskMessage {
        std::uint32_t task_type;
        std::uint32_t priority;
        std::uint32_t estimated_duration_ms;
    };

    struct StatusUpdateMessage {
        std::uint32_t active_threads;
        std::uint32_t pending_tasks;
        std::uint32_t completed_tasks;
        std::uint32_t failed_tasks;
        double avg_task_duration_ms;
        std::uint64_t uptime_ms;
    };

    struct ErrorMessage {
        std::uint32_t error_code;
        char error_description[256];
    };
}

class ProcessInfo {
public:
    ProcessInfo(int id, const QString& name)
        : id_(id)
        , name_(name)
        , status_("Starting")
        , process_(std::make_unique<QProcess>())
        , socket_(std::make_unique<QLocalSocket>())
        , start_time_(std::chrono::steady_clock::now())
    {
    }

    int getId() const { return id_; }
    QString getName() const { return name_; }
    QString getStatus() const { return status_; }
    void setStatus(const QString& status) { status_ = status; }

    QProcess* getProcess() { return process_.get(); }
    QLocalSocket* getSocket() { return socket_.get(); }

    ProcessStatistics& getStatistics() { return statistics_; }
    const ProcessStatistics& getStatistics() const { return statistics_; }

    std::chrono::milliseconds getUptime() const {
        auto now = std::chrono::steady_clock::now();
        return std::chrono::duration_cast<std::chrono::milliseconds>(now - start_time_);
    }

private:
    int id_;
    QString name_;
    QString status_;
    std::unique_ptr<QProcess> process_;
    std::unique_ptr<QLocalSocket> socket_;
    ProcessStatistics statistics_;
    std::chrono::steady_clock::time_point start_time_;
};

using ProcessInfoPtr = std::shared_ptr<ProcessInfo>;

#endif // PROCESSINFO_H
