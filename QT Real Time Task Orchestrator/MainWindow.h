#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSplitter>
#include <QTreeWidget>
#include <QTableView>
#include <QLabel>
#include <QTimer>
#include <QSpinBox>
#include <QComboBox>
#include <QAction>

#include <memory>

#include "OrchestratorManager.h"
#include "ProcessInfo.h"
#include "ProcessTableModel.h"
#include "ChartWidget.h"

class QHeaderView;
class QGroupBox;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

private slots:
    void onSpawnWorker();
    void onKillWorker();
    void onKillAllWorkers();
    void onChangeStrategy();
    void onSendTask();
    void onProcessSpawned(int worker_id, QString name);
    void onProcessKilled(int worker_id);
    void onProcessStatusUpdated(int worker_id);
    void onProcessError(int worker_id, QString error);
    void onUndo();
    void onRedo();
    void onProcessSelectionChanged();
    void updateStatistics();
    void updateCharts();

private:
    void setupUI();
    void setupMenuBar();
    void setupToolBar();
    void setupStatusBar();
    void setupConnections();

    void createControlPanel();
    void createProcessListWidget();
    void createProcessTableWidget();
    void createChartsWidget();

    void updateUIState();
    void showError(const QString& title, const QString& message);

    std::unique_ptr<OrchestratorManager> manager_;
    ProcessTableModel* process_model_;

    QWidget* control_panel_;
    QSplitter* main_splitter_;
    QSplitter* right_splitter_;
    QTreeWidget* process_tree_;
    QTableView* process_table_;
    ChartWidget* chart_widget_;

    QSpinBox* threads_spinbox_;
    QComboBox* strategy_combo_;
    QComboBox* task_type_combo_;
    QSpinBox* priority_spinbox_;

    QMenu* file_menu_;
    QMenu* worker_menu_;
    QMenu* edit_menu_;
    QToolBar* main_toolbar_;

    QAction* spawn_action_;
    QAction* kill_action_;
    QAction* kill_all_action_;
    QAction* undo_action_;
    QAction* redo_action_;

    QLabel* status_label_;
    QLabel* workers_label_;
    QLabel* tasks_label_;

    int selected_worker_id_;
    std::unique_ptr<QTimer> update_timer_;
    std::unique_ptr<QTimer> chart_timer_;
};

#endif // MAINWINDOW_H
