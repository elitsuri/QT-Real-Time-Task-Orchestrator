#include "Scheduler.h"
#include "TaskFactory.h"
#include "Logger.h"
#include "ProcessInfo.h"   // בשביל IPCProtocol

#include <QCoreApplication>
#include <QLocalSocket>
#include <QTimer>
#include <iostream>
#include <memory>
#include <atomic>
#include <numeric>

class WorkerProcess : public QObject {
    Q_OBJECT

public:
    WorkerProcess(int worker_id, const QString& server_name, int num_threads, const QString& strategy)
        : worker_id_(worker_id)
        , server_name_(server_name)
        , num_threads_(num_threads)
        , strategy_(strategy)
        , socket_(std::make_unique<QLocalSocket>())
        , running_(true)
        , completed_tasks_(0)
        , failed_tasks_(0)
        , next_task_id_(0)
        , start_time_(std::chrono::steady_clock::now())
    {
        scheduler_ = createScheduler(num_threads_, strategy_);

        connectToMaster();

        status_timer_ = std::make_unique<QTimer>();
        connect(status_timer_.get(), &QTimer::timeout,
            this, &WorkerProcess::sendStatusUpdate);
        status_timer_->start(2000);

        task_timer_ = std::make_unique<QTimer>();
        connect(task_timer_.get(), &QTimer::timeout,
            this, &WorkerProcess::processTasks);
        task_timer_->start(100);

        LOG_INFO("WorkerProcess " + std::to_string(worker_id_) + " initialized");
    }

    ~WorkerProcess() override {
        if (scheduler_) {
            scheduler_->shutdown();
        }
        LOG_INFO("WorkerProcess " + std::to_string(worker_id_) + " destroyed");
    }

private slots:
    void onConnected() {
        LOG_INFO("Connected to master");

        IPCProtocol::Message header;
        header.type = IPCProtocol::MessageType::WORKER_READY;
        header.payload_size = 0;

        sendMessage(header, nullptr, 0);
    }

    void onDisconnected() {
        LOG_WARNING("Disconnected from master");
        running_ = false;
        QCoreApplication::quit();
    }

    void onReadyRead() {
        handleIncomingMessage();
    }

    void sendStatusUpdate() {
        if (!scheduler_) return;

        IPCProtocol::StatusUpdateMessage status{};
        status.active_threads = scheduler_->getActiveTasks();
        status.pending_tasks = scheduler_->getPendingTasks();
        status.completed_tasks = static_cast<std::uint32_t>(completed_tasks_.load());
        status.failed_tasks = static_cast<std::uint32_t>(failed_tasks_.load());

        auto active_tasks = scheduler_->getActiveTasksCopy();
        if (!active_tasks.empty()) {
            long long total_duration = std::accumulate(
                active_tasks.begin(), active_tasks.end(), 0LL,
                [](long long sum, const TaskPtr& task) {
                    return sum + task->getDuration().count();
                });
            status.avg_task_duration_ms =
                static_cast<double>(total_duration) / active_tasks.size();
        }
        else {
            status.avg_task_duration_ms = 0.0;
        }

        status.uptime_ms = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - start_time_).count());

        IPCProtocol::Message header;
        header.type = IPCProtocol::MessageType::STATUS_UPDATE;
        header.payload_size = static_cast<std::uint32_t>(sizeof(status));

        sendMessage(header, &status, sizeof(status));
    }

    void processTasks() {
        if (scheduler_) {
            scheduler_->processPendingTasks();
            scheduler_->cleanupCompletedTasks();
        }
    }

private:
    void connectToMaster() {
        connect(socket_.get(), &QLocalSocket::connected,
            this, &WorkerProcess::onConnected);
        connect(socket_.get(), &QLocalSocket::disconnected,
            this, &WorkerProcess::onDisconnected);
        connect(socket_.get(), &QLocalSocket::readyRead,
            this, &WorkerProcess::onReadyRead);

        socket_->connectToServer(server_name_);

        if (!socket_->waitForConnected(3000)) {
            LOG_ERROR("Failed to connect to master");
            QCoreApplication::exit(1);
        }
    }

    std::unique_ptr<Scheduler> createScheduler(int num_threads, const QString& strategy) {
        std::unique_ptr<SchedulingStrategy> sched_strategy;

        if (strategy == "FIFO") {
            sched_strategy = std::make_unique<FIFOStrategy>();
        }
        else if (strategy == "Priority") {
            sched_strategy = std::make_unique<PriorityStrategy>();
        }
        else if (strategy == "Shortest Task First") {
            sched_strategy = std::make_unique<ShortestTaskFirstStrategy>();
        }
        else {
            sched_strategy = std::make_unique<TypeAndPriorityStrategy>();
        }

        return std::make_unique<Scheduler>(num_threads, std::move(sched_strategy));
    }

    void handleIncomingMessage() {
        while (true) {
            if (socket_->bytesAvailable() < static_cast<qint64>(sizeof(IPCProtocol::Message))) {
                return;
            }

            IPCProtocol::Message header;
            socket_->peek(reinterpret_cast<char*>(&header), sizeof(header));

            qint64 total_size = static_cast<qint64>(sizeof(header)) +
                static_cast<qint64>(header.payload_size);

            if (socket_->bytesAvailable() < total_size) {
                return;
            }

            socket_->read(reinterpret_cast<char*>(&header), sizeof(header));

            QByteArray payload;
            if (header.payload_size > 0) {
                payload.resize(static_cast<int>(header.payload_size));
                socket_->read(payload.data(), payload.size());
            }

            switch (header.type) {
            case IPCProtocol::MessageType::STOP_WORKER: {
                LOG_INFO("Received STOP_WORKER command");
                running_ = false;
                QCoreApplication::quit();
                return;
            }

            case IPCProtocol::MessageType::ADD_TASK: {
                if (payload.size() != static_cast<int>(sizeof(IPCProtocol::AddTaskMessage))) {
                    LOG_ERROR("ADD_TASK payload size mismatch");
                    break;
                }

                IPCProtocol::AddTaskMessage task_msg{};
                std::memcpy(&task_msg, payload.constData(), sizeof(task_msg));

                auto task_type = static_cast<TaskType>(task_msg.task_type);
                auto func = TaskFactory::createTask(task_type, next_task_id_++);

                scheduler_->addTask(
                    task_type,
                    std::move(func),
                    static_cast<int>(task_msg.priority),
                    std::chrono::milliseconds(task_msg.estimated_duration_ms)
                );

                LOG_INFO("Task added: type=" + std::to_string(task_msg.task_type) +
                    ", priority=" + std::to_string(task_msg.priority));
                break;
            }

            case IPCProtocol::MessageType::CHANGE_STRATEGY: {
                QString strategy;
                if (!payload.isEmpty()) {
                    strategy = QString::fromUtf8(payload);
                }
                else {
                    strategy = "FIFO";
                }

                strategy_ = strategy;
                scheduler_ = createScheduler(num_threads_, strategy_);

                LOG_INFO("Strategy changed to: " + strategy_.toStdString());
                break;
            }

            case IPCProtocol::MessageType::REQUEST_STATUS: {
                sendStatusUpdate();
                break;
            }

            case IPCProtocol::MessageType::KEEP_ALIVE: {
                IPCProtocol::Message ack_header;
                ack_header.type = IPCProtocol::MessageType::KEEP_ALIVE_ACK;
                ack_header.payload_size = 0;
                sendMessage(ack_header, nullptr, 0);
                break;
            }

            default:
                break;
            }
        }
    }

    void sendMessage(const IPCProtocol::Message& header,
        const void* payload,
        std::size_t payload_size) {
        if (!socket_ || socket_->state() != QLocalSocket::ConnectedState) {
            return;
        }

        QByteArray buffer;
        buffer.append(reinterpret_cast<const char*>(&header), sizeof(header));

        if (payload && payload_size > 0) {
            buffer.append(reinterpret_cast<const char*>(payload),
                static_cast<int>(payload_size));
        }

        socket_->write(buffer);
        socket_->flush();
    }

    int worker_id_;
    QString server_name_;
    int num_threads_;
    QString strategy_;

    std::unique_ptr<QLocalSocket> socket_;
    std::unique_ptr<Scheduler> scheduler_;
    std::unique_ptr<QTimer> status_timer_;
    std::unique_ptr<QTimer> task_timer_;

    std::atomic<bool> running_;
    std::atomic<int> completed_tasks_;
    std::atomic<int> failed_tasks_;
    int next_task_id_;

    std::chrono::steady_clock::time_point start_time_;
};

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);

    if (argc < 5) {
        std::cerr << "Usage: WorkerProcess <worker_id> <server_name> <num_threads> <strategy>\n";
        return 1;
    }

    int worker_id = QString::fromLocal8Bit(argv[1]).toInt();
    QString server_name = QString::fromLocal8Bit(argv[2]);
    int num_threads = QString::fromLocal8Bit(argv[3]).toInt();
    QString strategy = QString::fromLocal8Bit(argv[4]);

    Logger::getInstance().setLogToConsole(true);
    Logger::getInstance().setLogToFile(true,
        QString("worker_%1.log").arg(worker_id).toStdString());

    WorkerProcess worker(worker_id, server_name, num_threads, strategy);

    return app.exec();
}

#include "WorkerMain.moc"
