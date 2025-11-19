#include "OrchestratorManager.h"
#include "Logger.h"

#include <QCoreApplication>
#include <QDir>
#include <QDataStream>
#include <QByteArray>

#include <algorithm>

OrchestratorManager::OrchestratorManager(QObject* parent)
    : QObject(parent)
    , next_worker_id_(1)
    , ipc_server_(std::make_unique<QLocalServer>())
    , keep_alive_timer_(std::make_unique<QTimer>())
{
    setupIPC();

    connect(ipc_server_.get(), &QLocalServer::newConnection,
        this, &OrchestratorManager::onNewConnection);

    connect(keep_alive_timer_.get(), &QTimer::timeout,
        this, &OrchestratorManager::onKeepAliveTimer);

    keep_alive_timer_->start(5000);
}

OrchestratorManager::~OrchestratorManager() {
    killAllWorkers();
}

void OrchestratorManager::setupIPC() {
    server_name_ = QString("Orchestrator_%1").arg(QCoreApplication::applicationPid());

    if (!ipc_server_->listen(server_name_)) {
        LOG_ERROR("Failed to start IPC server: " + ipc_server_->errorString().toStdString());
        return;
    }

    LOG_INFO("IPC server started: " + server_name_.toStdString());
}

QString OrchestratorManager::getWorkerExecutablePath() const {
    // כאן אתה מתאים לשם האמיתי של ה worker שלך
    QDir dir(QCoreApplication::applicationDirPath());
#ifdef _WIN32
    return dir.filePath("WorkerProcess.exe");
#else
    return dir.filePath("WorkerProcess");
#endif
}

void OrchestratorManager::spawnWorker(int num_threads, const QString& strategy) {
    int worker_id = next_worker_id_++;
    QString worker_name = QString("Worker-%1").arg(worker_id);

    auto process_info = std::make_shared<ProcessInfo>(worker_id, worker_name);
    QProcess* process = process_info->getProcess();

    QString program = getWorkerExecutablePath();
    QStringList args;
    args << QString::number(worker_id);
    args << server_name_;
    args << QString::number(num_threads);
    args << strategy;

    connect(process, &QProcess::finished,
        this, &OrchestratorManager::onProcessFinished);

    process->start(program, args);

    if (!process->waitForStarted(3000)) {
        LOG_ERROR("Failed to start worker process: " + process->errorString().toStdString());
        emit processError(worker_id, "Failed to start process");
        return;
    }

    processes_[worker_id] = process_info;
    process_info->setStatus("Running");

    LOG_INFO("Worker spawned: " + std::to_string(worker_id));
    emit processSpawned(worker_id, worker_name);
}

void OrchestratorManager::killWorker(int worker_id) {
    auto it = processes_.find(worker_id);
    if (it == processes_.end()) {
        return;
    }

    auto process_info = it->second;
    QProcess* process = process_info->getProcess();

    if (process->state() != QProcess::NotRunning) {
        process->kill();
        process->waitForFinished(2000);
    }

    processes_.erase(it);
    LOG_INFO("Worker killed: " + std::to_string(worker_id));
    emit processKilled(worker_id);
}

void OrchestratorManager::killAllWorkers() {
    std::vector<int> ids;
    ids.reserve(processes_.size());
    for (const auto& pair : processes_) {
        ids.push_back(pair.first);
    }
    for (int id : ids) {
        killWorker(id);
    }
}

ProcessInfoPtr OrchestratorManager::getProcess(int worker_id) const {
    auto it = processes_.find(worker_id);
    if (it == processes_.end()) {
        return nullptr;
    }
    return it->second;
}

std::vector<ProcessInfoPtr> OrchestratorManager::getAllProcesses() const {
    std::vector<ProcessInfoPtr> res;
    res.reserve(processes_.size());
    for (const auto& pair : processes_) {
        res.push_back(pair.second);
    }
    return res;
}

void OrchestratorManager::executeCommand(const std::shared_ptr<Command>& cmd) {
    if (!cmd) return;
    cmd->execute();
    undo_stack_.push_back(cmd);
    redo_stack_.clear();
}

void OrchestratorManager::undo() {
    if (undo_stack_.empty()) return;
    auto cmd = undo_stack_.back();
    undo_stack_.pop_back();
    if (cmd->canUndo()) {
        cmd->undo();
    }
    redo_stack_.push_back(cmd);
}

void OrchestratorManager::redo() {
    if (redo_stack_.empty()) return;
    auto cmd = redo_stack_.back();
    redo_stack_.pop_back();
    cmd->execute();
    undo_stack_.push_back(cmd);
}

bool OrchestratorManager::canUndo() const {
    return !undo_stack_.empty();
}

bool OrchestratorManager::canRedo() const {
    return !redo_stack_.empty();
}

void OrchestratorManager::sendTaskToWorker(int worker_id, int task_type, int priority) {
    auto it = processes_.find(worker_id);
    if (it == processes_.end()) {
        return;
    }

    IPCProtocol::Message header;
    header.type = IPCProtocol::MessageType::ADD_TASK;
    header.payload_size = sizeof(IPCProtocol::AddTaskMessage);

    IPCProtocol::AddTaskMessage payload;
    payload.task_type = static_cast<std::uint32_t>(task_type);
    payload.priority = static_cast<std::uint32_t>(priority);
    payload.estimated_duration_ms = 200;

    sendMessage(it->second->getSocket(), header, &payload, sizeof(payload));
}

void OrchestratorManager::changeWorkerStrategy(int worker_id, const QString& strategy) {
    auto it = processes_.find(worker_id);
    if (it == processes_.end()) {
        return;
    }

    QByteArray data = strategy.toUtf8();

    IPCProtocol::Message header;
    header.type = IPCProtocol::MessageType::CHANGE_STRATEGY;
    header.payload_size = static_cast<std::uint32_t>(data.size());

    sendMessage(it->second->getSocket(), header, data.constData(), data.size());
}

void OrchestratorManager::onNewConnection() {
    while (ipc_server_->hasPendingConnections()) {
        QLocalSocket* socket = ipc_server_->nextPendingConnection();

        connect(socket, &QLocalSocket::readyRead,
            this, &OrchestratorManager::onReadyRead);
        connect(socket, &QLocalSocket::disconnected,
            this, &OrchestratorManager::onSocketDisconnected);

        pending_sockets_.push_back(socket);
    }
}

void OrchestratorManager::onReadyRead() {
    QLocalSocket* socket = qobject_cast<QLocalSocket*>(sender());
    if (!socket) {
        return;
    }
    handleIncomingMessage(socket);
}

void OrchestratorManager::onSocketDisconnected() {
    QLocalSocket* socket = qobject_cast<QLocalSocket*>(sender());
    if (!socket) {
        return;
    }

    auto it = std::find(pending_sockets_.begin(), pending_sockets_.end(), socket);
    if (it != pending_sockets_.end()) {
        pending_sockets_.erase(it);
    }

    socket->deleteLater();
}

void OrchestratorManager::onProcessFinished(int exitCode, QProcess::ExitStatus status) {
    Q_UNUSED(exitCode);
    Q_UNUSED(status);

    QProcess* proc = qobject_cast<QProcess*>(sender());
    if (!proc) {
        return;
    }

    auto it = std::find_if(processes_.begin(), processes_.end(),
        [proc](const auto& pair) {
            return pair.second->getProcess() == proc;
        });

    if (it != processes_.end()) {
        int worker_id = it->first;
        LOG_WARNING("Worker " + std::to_string(worker_id) + " finished");
        emit processKilled(worker_id);
        processes_.erase(it);
    }
}

void OrchestratorManager::onKeepAliveTimer() {
    IPCProtocol::Message header;
    header.type = IPCProtocol::MessageType::KEEP_ALIVE;
    header.payload_size = 0;

    for (auto& pair : processes_) {
        sendMessage(pair.second->getSocket(), header, nullptr, 0);
    }
}

void OrchestratorManager::handleIncomingMessage(QLocalSocket* socket) {
    if (socket->bytesAvailable() < static_cast<qint64>(sizeof(IPCProtocol::Message))) {
        return;
    }

    IPCProtocol::Message header;
    socket->read(reinterpret_cast<char*>(&header), sizeof(header));

    QByteArray payload;
    if (header.payload_size > 0) {
        payload.resize(static_cast<int>(header.payload_size));
        socket->read(payload.data(), payload.size());
    }

    // כאן אפשר לפרש את ההודעה ולעדכן סטטיסטיקות וכו
    Q_UNUSED(payload);
}

void OrchestratorManager::sendMessage(QLocalSocket* socket,
    const IPCProtocol::Message& header,
    const void* payload,
    std::size_t payload_size) {
    if (!socket || socket->state() != QLocalSocket::ConnectedState) {
        return;
    }

    QByteArray buffer;
    buffer.append(reinterpret_cast<const char*>(&header), sizeof(header));

    if (payload && payload_size > 0) {
        buffer.append(reinterpret_cast<const char*>(payload),
            static_cast<int>(payload_size));
    }

    socket->write(buffer);
    socket->flush();
}
