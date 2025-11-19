#ifndef PROCESSTABLEMODEL_H
#define PROCESSTABLEMODEL_H

#include <QAbstractTableModel>
#include "ProcessInfo.h"
#include <vector>
#include <algorithm>

class ProcessTableModel : public QAbstractTableModel {
    Q_OBJECT

public:
    enum Column {
        COL_ID = 0,
        COL_NAME,
        COL_STATUS,
        COL_THREADS,
        COL_PENDING,
        COL_COMPLETED,
        COL_FAILED,
        COL_AVG_DURATION,
        COL_UPTIME,
        COL_COUNT
    };

    explicit ProcessTableModel(QObject* parent = nullptr)
        : QAbstractTableModel(parent)
    {}

    int rowCount(const QModelIndex& parent = QModelIndex()) const override {
        return parent.isValid() ? 0 : static_cast<int>(processes_.size());
    }

    int columnCount(const QModelIndex& parent = QModelIndex()) const override {
        return parent.isValid() ? 0 : COL_COUNT;
    }

    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override {
        if (!index.isValid() || index.row() >= static_cast<int>(processes_.size())) {
            return QVariant();
        }

        const auto& process = processes_[index.row()];
        const auto& stats = process->getStatistics();

        if (role == Qt::DisplayRole) {
            switch (index.column()) {
                case COL_ID:
                    return process->getId();
                case COL_NAME:
                    return process->getName();
                case COL_STATUS:
                    return process->getStatus();
                case COL_THREADS:
                    return static_cast<int>(stats.active_threads);
                case COL_PENDING:
                    return static_cast<int>(stats.pending_tasks);
                case COL_COMPLETED:
                    return static_cast<int>(stats.completed_tasks);
                case COL_FAILED:
                    return static_cast<int>(stats.failed_tasks);
                case COL_AVG_DURATION:
                    return QString::number(stats.avg_task_duration_ms, 'f', 2) + " ms";
                case COL_UPTIME:
                    return formatUptime(process->getUptime());
            }
        }

        return QVariant();
    }

    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override {
        if (role != Qt::DisplayRole || orientation != Qt::Horizontal) {
            return QVariant();
        }

        switch (section) {
            case COL_ID: return "ID";
            case COL_NAME: return "Worker Name";
            case COL_STATUS: return "Status";
            case COL_THREADS: return "Active Threads";
            case COL_PENDING: return "Pending Tasks";
            case COL_COMPLETED: return "Completed";
            case COL_FAILED: return "Failed";
            case COL_AVG_DURATION: return "Avg Duration";
            case COL_UPTIME: return "Uptime";
            default: return QVariant();
        }
    }

    void setProcesses(const std::vector<ProcessInfoPtr>& processes) {
        beginResetModel();
        processes_ = processes;
        
        // שימוש ב-STL algorithm - sort לפי ID
        std::sort(processes_.begin(), processes_.end(),
            [](const ProcessInfoPtr& a, const ProcessInfoPtr& b) {
                return a->getId() < b->getId();
            });
        
        endResetModel();
    }

    void updateProcess(ProcessInfoPtr process) {
        // מציאת התהליך ועדכונו - שימוש ב-find_if
        auto it = std::find_if(processes_.begin(), processes_.end(),
            [&process](const ProcessInfoPtr& p) {
                return p->getId() == process->getId();
            });

        if (it != processes_.end()) {
            int row = static_cast<int>(std::distance(processes_.begin(), it));
            emit dataChanged(index(row, 0), index(row, COL_COUNT - 1));
        }
    }

    void addProcess(ProcessInfoPtr process) {
        beginInsertRows(QModelIndex(), static_cast<int>(processes_.size()), 
                       static_cast<int>(processes_.size()));
        processes_.push_back(process);
        endInsertRows();
    }

    void removeProcess(int process_id) {
        // שימוש ב-STL algorithm - find_if + erase
        auto it = std::find_if(processes_.begin(), processes_.end(),
            [process_id](const ProcessInfoPtr& p) {
                return p->getId() == process_id;
            });

        if (it != processes_.end()) {
            int row = static_cast<int>(std::distance(processes_.begin(), it));
            beginRemoveRows(QModelIndex(), row, row);
            processes_.erase(it);
            endRemoveRows();
        }
    }

    ProcessInfoPtr getProcess(const QModelIndex& index) const {
        if (!index.isValid() || index.row() >= static_cast<int>(processes_.size())) {
            return nullptr;
        }
        return processes_[index.row()];
    }

private:
    QString formatUptime(std::chrono::milliseconds uptime) const {
        auto seconds = std::chrono::duration_cast<std::chrono::seconds>(uptime).count();
        auto minutes = seconds / 60;
        auto hours = minutes / 60;
        
        seconds %= 60;
        minutes %= 60;
        
        return QString("%1:%2:%3")
            .arg(hours, 2, 10, QChar('0'))
            .arg(minutes, 2, 10, QChar('0'))
            .arg(seconds, 2, 10, QChar('0'));
    }

    std::vector<ProcessInfoPtr> processes_;
};

#endif // PROCESSTABLEMODEL_H
