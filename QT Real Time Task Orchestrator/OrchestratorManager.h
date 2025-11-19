#ifndef ORCHESTRATORMANAGER_H
#define ORCHESTRATORMANAGER_H

#include <QObject>
#include <QProcess>
#include <QLocalServer>
#include <QLocalSocket>
#include <QTimer>
#include <QString>

#include <map>
#include <vector>
#include <memory>

#include "ProcessInfo.h"
#include "Command.h"

class OrchestratorManager : public QObject {
    Q_OBJECT
public:
    explicit OrchestratorManager(QObject* parent = nullptr);
    ~OrchestratorManager() override;

    void spawnWorker(int num_threads, const QString& strategy);
    void killWorker(int worker_id);
    void killAllWorkers();

    void sendTaskToWorker(int worker_id, int task_type, int priority);
    void changeWorkerStrategy(int worker_id, const QString& strategy);

    ProcessInfoPtr getProcess(int worker_id) const;
    std::vector<ProcessInfoPtr> getAllProcesses() const;

    void executeCommand(const std::shared_ptr<Command>& cmd);
    void undo();
    void redo();
    bool canUndo() const;
    bool canRedo() const;

signals:
    void processSpawned(int worker_id, QString name);
    void processKilled(int worker_id);
    void processStatusUpdated(int worker_id);
    void processError(int worker_id, QString error);

private slots:
    void onNewConnection();
    void onReadyRead();
    void onSocketDisconnected();
    void onProcessFinished(int exitCode, QProcess::ExitStatus status);
    void onKeepAliveTimer();

private:
    void setupIPC();
    QString getWorkerExecutablePath() const;
    void handleIncomingMessage(QLocalSocket* socket);
    void sendMessage(QLocalSocket* socket,
        const IPCProtocol::Message& header,
        const void* payload,
        std::size_t payload_size);

    int next_worker_id_;
    std::map<int, ProcessInfoPtr> processes_;

    std::unique_ptr<QLocalServer> ipc_server_;
    QString server_name_;
    std::vector<QLocalSocket*> pending_sockets_;
    std::unique_ptr<QTimer> keep_alive_timer_;

    std::vector<std::shared_ptr<Command>> undo_stack_;
    std::vector<std::shared_ptr<Command>> redo_stack_;
};

#endif // ORCHESTRATORMANAGER_H
