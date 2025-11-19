#include "MainWindow.h"

#include <QMessageBox>
#include <QGroupBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QToolBar>
#include <QMenu>
#include <QMenuBar>
#include <QStatusBar>

#include "Command.h"
#include "Logger.h"
#include "Task.h"

// פקודות לדוגמה
class SpawnWorkerCommand : public Command {
public:
    SpawnWorkerCommand(OrchestratorManager* manager, int threads, QString strategy)
        : manager_(manager), threads_(threads), strategy_(std::move(strategy)), worker_id_(-1)
    {
    }

    void execute() override {
        manager_->spawnWorker(threads_, strategy_);
    }

    void undo() override {
        if (worker_id_ != -1) {
            manager_->killWorker(worker_id_);
        }
    }

    std::string getDescription() const override {
        return "Spawn Worker";
    }

    bool canUndo() const override { return worker_id_ != -1; }

    void setWorkerId(int id) { worker_id_ = id; }

private:
    OrchestratorManager* manager_;
    int threads_;
    QString strategy_;
    int worker_id_;
};

class KillWorkerCommand : public Command {
public:
    KillWorkerCommand(OrchestratorManager* manager, int worker_id)
        : manager_(manager), worker_id_(worker_id)
    {
    }

    void execute() override {
        manager_->killWorker(worker_id_);
    }

    void undo() override {
        // אין כאן undo אמיתי
    }

    std::string getDescription() const override {
        return "Kill Worker " + std::to_string(worker_id_);
    }

    bool canUndo() const override { return false; }

private:
    OrchestratorManager* manager_;
    int worker_id_;
};

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , manager_(std::make_unique<OrchestratorManager>())
    , process_model_(new ProcessTableModel(this))
    , control_panel_(nullptr)
    , main_splitter_(nullptr)
    , right_splitter_(nullptr)
    , process_tree_(nullptr)
    , process_table_(nullptr)
    , chart_widget_(nullptr)
    , threads_spinbox_(nullptr)
    , strategy_combo_(nullptr)
    , task_type_combo_(nullptr)
    , priority_spinbox_(nullptr)
    , file_menu_(nullptr)
    , worker_menu_(nullptr)
    , edit_menu_(nullptr)
    , main_toolbar_(nullptr)
    , spawn_action_(nullptr)
    , kill_action_(nullptr)
    , kill_all_action_(nullptr)
    , undo_action_(nullptr)
    , redo_action_(nullptr)
    , status_label_(nullptr)
    , workers_label_(nullptr)
    , tasks_label_(nullptr)
    , selected_worker_id_(-1)
    , update_timer_(std::make_unique<QTimer>())
    , chart_timer_(std::make_unique<QTimer>())
{
    setWindowTitle("Real Time Task Orchestrator");
    resize(1400, 800);

    setupUI();
    setupMenuBar();
    setupToolBar();
    setupStatusBar();
    setupConnections();

    connect(update_timer_.get(), &QTimer::timeout, this, &MainWindow::updateStatistics);
    connect(chart_timer_.get(), &QTimer::timeout, this, &MainWindow::updateCharts);

    update_timer_->start(1000);
    chart_timer_->start(500);

    updateUIState();

    LOG_INFO("MainWindow initialized");
}

MainWindow::~MainWindow() {
    LOG_INFO("MainWindow destroyed");
}

void MainWindow::setupUI() {
    QWidget* central = new QWidget(this);
    setCentralWidget(central);

    QVBoxLayout* main_layout = new QVBoxLayout(central);

    createControlPanel();
    main_layout->addWidget(control_panel_);

    main_splitter_ = new QSplitter(Qt::Horizontal, this);

    createProcessListWidget();
    createProcessTableWidget();
    createChartsWidget();

    right_splitter_ = new QSplitter(Qt::Vertical, this);
    right_splitter_->addWidget(process_table_);
    right_splitter_->addWidget(chart_widget_);
    right_splitter_->setStretchFactor(0, 2);
    right_splitter_->setStretchFactor(1, 1);

    main_splitter_->addWidget(process_tree_);
    main_splitter_->addWidget(right_splitter_);
    main_splitter_->setStretchFactor(0, 1);
    main_splitter_->setStretchFactor(1, 3);

    main_layout->addWidget(main_splitter_);
}

void MainWindow::createControlPanel() {
    control_panel_ = new QWidget(this);
    QHBoxLayout* layout = new QHBoxLayout(control_panel_);

    // קונפיגורציה של Worker
    QGroupBox* worker_group = new QGroupBox("Worker Configuration", this);
    QFormLayout* worker_form = new QFormLayout(worker_group);

    threads_spinbox_ = new QSpinBox(this);
    threads_spinbox_->setRange(1, 16);
    threads_spinbox_->setValue(4);
    worker_form->addRow("Threads:", threads_spinbox_);

    strategy_combo_ = new QComboBox(this);
    strategy_combo_->addItem("FIFO");
    strategy_combo_->addItem("Priority");
    strategy_combo_->addItem("Shortest Task First");
    strategy_combo_->addItem("Type & Priority");
    worker_form->addRow("Strategy:", strategy_combo_);

    QPushButton* spawn_btn = new QPushButton("Spawn Worker", this);
    connect(spawn_btn, &QPushButton::clicked, this, &MainWindow::onSpawnWorker);
    worker_form->addRow(spawn_btn);

    layout->addWidget(worker_group);

    // קונפיגורציה של Task
    QGroupBox* task_group = new QGroupBox("Task Configuration", this);
    QFormLayout* task_form = new QFormLayout(task_group);

    task_type_combo_ = new QComboBox(this);
    task_type_combo_->addItem("Computation", static_cast<int>(TaskType::COMPUTATION));
    task_type_combo_->addItem("Data Processing", static_cast<int>(TaskType::DATA_PROCESSING));
    task_type_combo_->addItem("Sensor Simulation", static_cast<int>(TaskType::SENSOR_SIMULATION));
    task_type_combo_->addItem("Logging", static_cast<int>(TaskType::LOGGING));
    task_type_combo_->addItem("Network I/O", static_cast<int>(TaskType::NETWORK_IO));
    task_form->addRow("Type:", task_type_combo_);

    priority_spinbox_ = new QSpinBox(this);
    priority_spinbox_->setRange(0, 10);
    priority_spinbox_->setValue(5);
    task_form->addRow("Priority:", priority_spinbox_);

    QPushButton* send_task_btn = new QPushButton("Send Task", this);
    connect(send_task_btn, &QPushButton::clicked, this, &MainWindow::onSendTask);
    task_form->addRow(send_task_btn);

    layout->addWidget(task_group);
    layout->addStretch();
}

void MainWindow::createProcessListWidget() {
    process_tree_ = new QTreeWidget(this);
    process_tree_->setHeaderLabel("Running Workers");
    process_tree_->setMinimumWidth(200);

    connect(process_tree_, &QTreeWidget::itemSelectionChanged,
        this, &MainWindow::onProcessSelectionChanged);
}

void MainWindow::createProcessTableWidget() {
    process_table_ = new QTableView(this);
    process_table_->setModel(process_model_);
    process_table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    process_table_->setAlternatingRowColors(true);
    process_table_->horizontalHeader()->setStretchLastSection(true);
    process_table_->resizeColumnsToContents();
}

void MainWindow::createChartsWidget() {
    chart_widget_ = new ChartWidget(this);
}

void MainWindow::setupMenuBar() {
    file_menu_ = menuBar()->addMenu("&File");

    QAction* exit_action = file_menu_->addAction("E&xit");
    connect(exit_action, &QAction::triggered, this, &QWidget::close);

    worker_menu_ = menuBar()->addMenu("&Worker");

    spawn_action_ = worker_menu_->addAction("&Spawn Worker");
    connect(spawn_action_, &QAction::triggered, this, &MainWindow::onSpawnWorker);

    kill_action_ = worker_menu_->addAction("&Kill Selected Worker");
    connect(kill_action_, &QAction::triggered, this, &MainWindow::onKillWorker);

    kill_all_action_ = worker_menu_->addAction("Kill &All Workers");
    connect(kill_all_action_, &QAction::triggered, this, &MainWindow::onKillAllWorkers);

    edit_menu_ = menuBar()->addMenu("&Edit");

    undo_action_ = edit_menu_->addAction("&Undo");
    undo_action_->setShortcut(QKeySequence::Undo);
    connect(undo_action_, &QAction::triggered, this, &MainWindow::onUndo);

    redo_action_ = edit_menu_->addAction("&Redo");
    redo_action_->setShortcut(QKeySequence::Redo);
    connect(redo_action_, &QAction::triggered, this, &MainWindow::onRedo);
}

void MainWindow::setupToolBar() {
    main_toolbar_ = addToolBar("Main Toolbar");

    main_toolbar_->addAction(spawn_action_);
    main_toolbar_->addAction(kill_action_);
    main_toolbar_->addAction(kill_all_action_);
    main_toolbar_->addSeparator();
    main_toolbar_->addAction(undo_action_);
    main_toolbar_->addAction(redo_action_);
}

void MainWindow::setupStatusBar() {
    status_label_ = new QLabel("Ready", this);
    workers_label_ = new QLabel("Workers: 0", this);
    tasks_label_ = new QLabel("Tasks: 0", this);

    statusBar()->addWidget(status_label_, 1);
    statusBar()->addPermanentWidget(workers_label_);
    statusBar()->addPermanentWidget(tasks_label_);
}

void MainWindow::setupConnections() {
    connect(manager_.get(), &OrchestratorManager::processSpawned,
        this, &MainWindow::onProcessSpawned);
    connect(manager_.get(), &OrchestratorManager::processKilled,
        this, &MainWindow::onProcessKilled);
    connect(manager_.get(), &OrchestratorManager::processStatusUpdated,
        this, &MainWindow::onProcessStatusUpdated);
    connect(manager_.get(), &OrchestratorManager::processError,
        this, &MainWindow::onProcessError);
}

void MainWindow::onSpawnWorker() {
    int threads = threads_spinbox_->value();
    QString strategy = strategy_combo_->currentText();

    auto cmd = std::make_shared<SpawnWorkerCommand>(manager_.get(), threads, strategy);
    manager_->executeCommand(cmd);

    status_label_->setText("Worker spawned");
}

void MainWindow::onKillWorker() {
    if (selected_worker_id_ == -1) {
        QMessageBox::warning(this, "No Selection", "Please select a worker to kill");
        return;
    }

    auto cmd = std::make_shared<KillWorkerCommand>(manager_.get(), selected_worker_id_);
    manager_->executeCommand(cmd);

    selected_worker_id_ = -1;
    status_label_->setText("Worker killed");
}

void MainWindow::onKillAllWorkers() {
    auto reply = QMessageBox::question(this, "Confirm",
        "Are you sure you want to kill all workers?",
        QMessageBox::Yes | QMessageBox::No);
    if (reply == QMessageBox::Yes) {
        manager_->killAllWorkers();
        status_label_->setText("All workers killed");
    }
}

void MainWindow::onChangeStrategy() {
    if (selected_worker_id_ == -1) {
        return;
    }

    QString strategy = strategy_combo_->currentText();
    manager_->changeWorkerStrategy(selected_worker_id_, strategy);
}

void MainWindow::onSendTask() {
    if (selected_worker_id_ == -1) {
        QMessageBox::warning(this, "No Selection", "Please select a worker to send task to");
        return;
    }

    int task_type = task_type_combo_->currentData().toInt();
    int priority = priority_spinbox_->value();

    manager_->sendTaskToWorker(selected_worker_id_, task_type, priority);
    status_label_->setText("Task sent");
}

void MainWindow::onProcessSpawned(int worker_id, QString name) {
    QTreeWidgetItem* item = new QTreeWidgetItem(process_tree_);
    item->setText(0, name);
    item->setData(0, Qt::UserRole, worker_id);

    auto process = manager_->getProcess(worker_id);
    if (process) {
        process_model_->addProcess(process);
    }

    updateUIState();
}

void MainWindow::onProcessKilled(int worker_id) {
    for (int i = 0; i < process_tree_->topLevelItemCount(); ++i) {
        QTreeWidgetItem* item = process_tree_->topLevelItem(i);
        if (item->data(0, Qt::UserRole).toInt() == worker_id) {
            delete item;
            break;
        }
    }

    process_model_->removeProcess(worker_id);

    if (selected_worker_id_ == worker_id) {
        selected_worker_id_ = -1;
    }

    updateUIState();
}

void MainWindow::onProcessStatusUpdated(int worker_id) {
    auto process = manager_->getProcess(worker_id);
    if (process) {
        process_model_->updateProcess(process);
    }
}

void MainWindow::onProcessError(int worker_id, QString error) {
    Q_UNUSED(worker_id);
    showError("Worker Error", error);
}

void MainWindow::onUndo() {
    manager_->undo();
    updateUIState();
}

void MainWindow::onRedo() {
    manager_->redo();
    updateUIState();
}

void MainWindow::updateStatistics() {
    auto processes = manager_->getAllProcesses();

    std::size_t total_tasks = 0;
    for (const auto& p : processes) {
        total_tasks += p->getStatistics().completed_tasks;
    }

    workers_label_->setText(QString("Workers: %1").arg(processes.size()));
    tasks_label_->setText(QString("Tasks: %1").arg(total_tasks));
}

void MainWindow::updateCharts() {
    if (selected_worker_id_ == -1) {
        return;
    }

    auto process = manager_->getProcess(selected_worker_id_);
    if (!process) {
        return;
    }

    const auto& stats = process->getStatistics();
    chart_widget_->addDataPoint(
        stats.cpu_usage,
        static_cast<double>(stats.active_threads),
        stats.avg_task_duration_ms
    );
}

void MainWindow::onProcessSelectionChanged() {
    auto items = process_tree_->selectedItems();
    if (items.isEmpty()) {
        selected_worker_id_ = -1;
        updateUIState();
        return;
    }

    QTreeWidgetItem* item = items.first();
    selected_worker_id_ = item->data(0, Qt::UserRole).toInt();
    updateUIState();
}

void MainWindow::updateUIState() {
    bool has_selection = (selected_worker_id_ != -1);
    kill_action_->setEnabled(has_selection);
    kill_all_action_->setEnabled(!manager_->getAllProcesses().empty());
    undo_action_->setEnabled(manager_->canUndo());
    redo_action_->setEnabled(manager_->canRedo());
}

void MainWindow::showError(const QString& title, const QString& message) {
    QMessageBox::critical(this, title, message);
    LOG_ERROR(message.toStdString());
}
