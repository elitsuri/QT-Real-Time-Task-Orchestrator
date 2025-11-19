# תיאור ארכיטקטוני מפורט - Real Time Task Orchestrator

## 1. סקירה כללית

המערכת בנויה כמערכת Client-Server מבוזרת, בה:
- **Server (Master)**: תהליך TaskOrchestrator עם GUI
- **Clients (Workers)**: מספר תהליכי WorkerProcess

---

## 2. רכיבים עיקריים

### 2.1 Master Process - TaskOrchestrator

#### אחריות:
- ניהול מחזור חיים של Workers (יצירה, מעקב, כיבוי)
- ממשק משתמש גרפי
- תקשורת IPC עם Workers
- איסוף וצבירת סטטיסטיקות
- Command Pattern למקור פקודות ו-Undo/Redo

#### מודולים:

##### OrchestratorManager
- **תפקיד**: מנהל מרכזי של כל המערכת
- **אחריות**:
  - ניהול QLocalServer ל-IPC
  - מיפוי של ProcessId → ProcessInfo
  - שליחת/קבלת הודעות IPC
  - ניהול Command History
- **Thread Safety**: כל הפעולות מסונכרנות ב-Qt Event Loop

##### MainWindow
- **תפקיד**: GUI ראשי
- **רכיבים**:
  - QTreeWidget - רשימת Workers
  - QTableView + ProcessTableModel - טבלת מידע
  - ChartWidget - גרפים בזמן אמת
  - Control Panel - כפתורי בקרה
- **עדכונים**: מתבצעים דרך Signals/Slots (Observer Pattern)

##### ProcessTableModel
- **תפקיד**: Qt Model לתצוגת Workers
- **מימוש**: QAbstractTableModel
- **עמודות**: ID, Name, Status, Threads, Tasks, Duration, Uptime
- **עדכון**: Reactive - מתעדכן עם כל שינוי ב-ProcessInfo

##### ChartWidget
- **תפקיד**: ויזואליזציה של מדדים
- **מדדים**:
  1. CPU Load (אדום)
  2. Active Threads (כחול)
  3. Avg Response Time (ירוק)
- **מימוש**: ציור ידני ב-QPainter
- **נתונים**: std::deque עם גלילה אוטומטית

### 2.2 Worker Process - WorkerProcess

#### אחריות:
- הרצת Thread Pool
- ביצוע משימות
- דיווח סטטוס תקופתי
- תקשורת IPC עם Master

#### מודולים:

##### Scheduler
- **תפקיד**: תזמון ועיבוד משימות
- **רכיבים**:
  - ThreadPool<TaskPtr> - pool של threads
  - std::vector<TaskPtr> pending_tasks - משימות בהמתנה
  - std::unique_ptr<SchedulingStrategy> - אסטרטגיה נוכחית
- **זרימה**:
  1. addTask() - הוספת משימה לרשימת ההמתנה
  2. processPendingTasks() - מיון לפי Strategy והזרמה ל-ThreadPool
  3. ThreadPool מבצע את המשימות
  4. cleanupCompletedTasks() - ניקוי משימות שהסתיימו

##### ThreadPool<TaskType>
- **תפקיד**: pool של threads worker
- **מימוש**:
  - std::vector<std::thread> workers_
  - ThreadSafeQueue<TaskType> task_queue_
  - std::atomic<bool> stop_
  - std::atomic<size_t> active_tasks_
- **זרימה**:
  1. Constructor: יצירת N threads
  2. workerThread(): לולאה אינסופית - pop מהתור, ביצוע, חזרה
  3. enqueue(): הוספת משימה לתור
  4. shutdown(): סגירה מסודרת

##### ThreadSafeQueue<T>
- **תפקיד**: תור thread-safe עם חסימה
- **סנכרון**:
  - std::mutex mutex_
  - std::condition_variable condition_
- **פעולות**:
  - push(): הוספה + notify_one()
  - pop(): חסימה עד שיש אלמנט
  - try_pop(): ניסיון ללא חסימה (std::optional)
  - shutdown(): משחרר את כל ה-threads החוסמים

##### Task
- **תפקיד**: ייצוג משימה בודדת
- **שדות**:
  - TaskFunction func_ - הפונקציה לביצוע
  - TaskType type_ - סוג המשימה
  - int priority_ - עדיפות
  - TaskStatus status_ - מצב (Pending, Running, Completed, Failed)
  - time_points - זמני התחלה וסיום
- **ביצוע**: execute() - מבצע את func_ ומעדכן status

---

## 3. זרימת תקשורת IPC

### 3.1 אתחול

```
Master:
  1. QLocalServer::listen(server_name)
  2. wait for connections...

Worker:
  1. QLocalSocket::connectToServer(server_name)
  2. send WORKER_READY
  3. wait for commands...
```

### 3.2 הוספת משימה

```
User → MainWindow:
  - קליק על "Send Task"

MainWindow → OrchestratorManager:
  - sendTaskToWorker(worker_id, task_type, priority)

OrchestratorManager → Worker (IPC):
  Message: ADD_TASK
  Payload: {
    task_type: 0 (COMPUTATION),
    priority: 5,
    estimated_duration_ms: 150
  }

Worker:
  1. קבלת הודעה
  2. TaskFactory::createTask()
  3. scheduler_->addTask()
  4. processTasks() (בטיימר)
  5. ThreadPool מבצע

Worker → Master (IPC):
  Message: STATUS_UPDATE (כל 2 שניות)
  Payload: {
    active_threads: 3,
    pending_tasks: 5,
    completed_tasks: 42,
    ...
  }

Master:
  1. קבלת עדכון
  2. עדכון ProcessInfo
  3. emit processStatusUpdated()

MainWindow:
  1. קבלת signal
  2. עדכון ProcessTableModel
  3. עדכון ChartWidget
```

### 3.3 Keep Alive Mechanism

```
Master (כל 5 שניות):
  - שליחת KEEP_ALIVE לכל Workers

Worker:
  - קבלת KEEP_ALIVE
  - שליחת KEEP_ALIVE_ACK

Master:
  - אם אין תגובה במשך 15 שניות → נחשב מנותק
  - הצגת שגיאה ב-GUI
```

---

## 4. תבניות עיצוב - מימוש מפורט

### 4.1 Observer Pattern

**מטרה**: הפרדה בין Model ל-View

**מימוש Qt**:
```cpp
// Model (Subject)
class OrchestratorManager : public QObject {
    Q_OBJECT
signals:
    void processSpawned(int worker_id, QString name);
    void processStatusUpdated(int worker_id);
};

// View (Observer)
class MainWindow : public QMainWindow {
    Q_OBJECT
private slots:
    void onProcessSpawned(int worker_id, QString name);
    void onProcessStatusUpdated(int worker_id);
};

// חיבור
connect(manager, &OrchestratorManager::processSpawned,
        window, &MainWindow::onProcessSpawned);
```

**יתרונות**:
- Loose coupling
- הוספת observers חדשים בקלות
- Qt מטפל באוטומטית בthread-safety

### 4.2 Strategy Pattern

**מטרה**: החלפת אלגוריתם בזמן ריצה

**מימוש**:
```cpp
// Strategy Interface
class SchedulingStrategy {
public:
    virtual void sortTasks(std::vector<TaskPtr>& tasks) = 0;
};

// Concrete Strategies
class FIFOStrategy : public SchedulingStrategy { ... };
class PriorityStrategy : public SchedulingStrategy { ... };

// Context
class Scheduler {
    std::unique_ptr<SchedulingStrategy> strategy_;
    
    void setStrategy(std::unique_ptr<SchedulingStrategy> s) {
        strategy_ = std::move(s);
    }
    
    void processPendingTasks() {
        strategy_->sortTasks(pending_tasks_);
        // העברה ל-ThreadPool...
    }
};
```

**זרימה**:
1. משתמש בוחר Strategy ב-GUI
2. MainWindow → OrchestratorManager → Worker (IPC)
3. Worker יוצר Strategy מתאימה
4. Scheduler->setStrategy()
5. משימות חדשות ימוינו לפי Strategy החדשה

### 4.3 Command Pattern

**מטרה**: Encapsulation של פעולות, Undo/Redo

**מימוש**:
```cpp
// Command Interface
class Command {
public:
    virtual void execute() = 0;
    virtual void undo() = 0;
    virtual bool canUndo() const = 0;
};

// Concrete Command
class SpawnWorkerCommand : public Command {
    OrchestratorManager* manager_;
    int worker_id_;
    
    void execute() override {
        manager_->spawnWorker(...);
    }
    
    void undo() override {
        manager_->killWorker(worker_id_);
    }
};

// Invoker
class CommandManager {
    std::vector<CommandPtr> undo_stack_;
    std::vector<CommandPtr> redo_stack_;
    
    void executeCommand(CommandPtr cmd) {
        cmd->execute();
        undo_stack_.push_back(cmd);
        redo_stack_.clear();
    }
    
    void undo() {
        auto cmd = undo_stack_.back();
        cmd->undo();
        redo_stack_.push_back(cmd);
        undo_stack_.pop_back();
    }
};
```

**פעולות נתמכות**:
- SpawnWorker (ניתן ל-Undo)
- KillWorker (לא ניתן ל-Undo - אי אפשר להחיות Worker)
- ChangeStrategy (ניתן ל-Undo)

### 4.4 Singleton Pattern

**מטרה**: נקודת גישה גלובלית אחת

**מימוש (Modern C++)**:
```cpp
class Logger {
public:
    static Logger& getInstance() {
        static Logger instance;  // נוצר פעם אחת, thread-safe מ-C++11
        return instance;
    }
    
    void log(LogLevel level, const std::string& msg) {
        std::lock_guard<std::mutex> lock(mutex_);
        // כתיבה לקובץ/קונסול
    }
    
private:
    Logger() = default;
    ~Logger() = default;
    
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;
    
    std::mutex mutex_;
};

// שימוש
LOG_INFO("Message from any thread");
```

**למה thread-safe?**
- C++11 מבטיח יצירה אטומית של static locals
- std::lock_guard מגן על כתיבה בו-זמנית

### 4.5 Factory Pattern

**מטרה**: יצירת אובייקטים מורכבים

**מימוש**:
```cpp
class TaskFactory {
public:
    static Task::TaskFunction createTask(TaskType type, int id) {
        switch (type) {
            case TaskType::COMPUTATION:
                return createComputationTask(id);
            case TaskType::DATA_PROCESSING:
                return createDataProcessingTask(id);
            // ...
        }
    }
    
private:
    static Task::TaskFunction createComputationTask(int id) {
        return [id]() {
            // חישוב מורכב...
        };
    }
};
```

**יתרונות**:
- הפרדה בין יצירה לשימוש
- קל להוסיף סוגי משימות חדשים
- קוד נקי ומסודר

---

## 5. STL מתקדם - שימושים

### 5.1 Algorithms על Tasks

#### מיון לפי קריטריונים מרובים
```cpp
// Functor מותאם אישית
struct TaskComparator {
    bool operator()(const TaskPtr& a, const TaskPtr& b) const {
        if (a->getType() != b->getType())
            return a->getType() < b->getType();
        return a->getPriority() > b->getPriority();
    }
};

std::sort(tasks.begin(), tasks.end(), TaskComparator());
```

#### חישוב סטטיסטיקות
```cpp
// ממוצע זמן ריצה
auto avg_duration = std::accumulate(tasks.begin(), tasks.end(), 0LL,
    [](long long sum, const TaskPtr& t) {
        return sum + t->getDuration().count();
    }) / tasks.size();

// מקסימום זמן
auto max_task = std::max_element(tasks.begin(), tasks.end(),
    [](const TaskPtr& a, const TaskPtr& b) {
        return a->getDuration() < b->getDuration();
    });

// ספירת משימות שנכשלו
auto failed_count = std::count_if(tasks.begin(), tasks.end(),
    [](const TaskPtr& t) {
        return t->getStatus() == TaskStatus::FAILED;
    });
```

#### המרות
```cpp
// המרת משימות לזמני ריצה (לגרף)
std::vector<double> durations;
std::transform(tasks.begin(), tasks.end(), 
               std::back_inserter(durations),
    [](const TaskPtr& t) {
        return static_cast<double>(t->getDuration().count());
    });
```

#### סינון
```cpp
// הפרדת משימות לפי סטטוס
auto completed_end = std::partition(tasks.begin(), tasks.end(),
    [](const TaskPtr& t) {
        return t->getStatus() == TaskStatus::COMPLETED;
    });

// מחיקת משימות שהסתיימו
tasks.erase(
    std::remove_if(tasks.begin(), tasks.end(),
        [](const TaskPtr& t) {
            return t->getStatus() != TaskStatus::RUNNING &&
                   t->getStatus() != TaskStatus::PENDING;
        }),
    tasks.end()
);
```

### 5.2 Thread-Safe Containers

#### ThreadSafeQueue - מימוש מלא
```cpp
template<typename T>
class ThreadSafeQueue {
public:
    void push(T value) {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.push(std::move(value));
        condition_.notify_one();  // להעיר thread אחד
    }
    
    T pop() {
        std::unique_lock<std::mutex> lock(mutex_);
        condition_.wait(lock, [this]{ 
            return !queue_.empty() || shutdown_; 
        });
        
        if (shutdown_ && queue_.empty())
            throw std::runtime_error("Queue shutdown");
            
        T value = std::move(queue_.front());
        queue_.pop();
        return value;
    }
    
private:
    std::queue<T> queue_;
    mutable std::mutex mutex_;
    std::condition_variable condition_;
    bool shutdown_ = false;
};
```

**נקודות מפתח**:
- `std::lock_guard` - RAII lock פשוט
- `std::unique_lock` - lock גמיש (יכול להישאר unlocked)
- `condition_variable` - חסימה יעילה (לא busy-wait)
- `std::move` - העברת ownership

---

## 6. מנגנוני סנכרון

### 6.1 ברמת Thread

```cpp
// ThreadPool
class ThreadPool {
    std::vector<std::thread> workers_;       // Threads
    ThreadSafeQueue<TaskPtr> task_queue_;    // תור משותף
    std::atomic<bool> stop_;                 // דגל עצירה
    std::atomic<size_t> active_tasks_;       // מונה אטומי
};
```

### 6.2 ברמת Process

```cpp
// OrchestratorManager
class OrchestratorManager {
    std::map<int, ProcessInfoPtr> processes_;  // רשימת Workers
    mutable std::mutex mutex_;                 // הגנה על processes_
    
    std::vector<ProcessInfoPtr> getAllProcesses() const {
        std::lock_guard<std::mutex> lock(mutex_);
        // ...
    }
};
```

### 6.3 IPC

```cpp
// תקשורת בין תהליכים
QLocalServer (Master) ↔ QLocalSocket (Workers)

// פרוטוקול:
[Header: 5 bytes] [Payload: variable]
  MessageType (1)
  PayloadSize (4)
```

---

## 7. ניהול משאבים (RAII)

### 7.1 Threads

```cpp
class ThreadPool {
    ~ThreadPool() {
        shutdown();  // עצירה מסודרת
        for (auto& t : workers_) {
            if (t.joinable())
                t.join();  // המתנה לסיום
        }
    }
};
```

### 7.2 Processes

```cpp
class OrchestratorManager {
    ~OrchestratorManager() {
        killAllWorkers();  // סגירת כל ה-Workers
        if (ipc_server_->isListening())
            ipc_server_->close();
    }
};
```

### 7.3 Files

```cpp
class Logger {
    ~Logger() {
        if (file_.is_open())
            file_.close();
    }
};
```

---

## 8. Performance Considerations

### 8.1 Thread Pool Sizing

```
Optimal Threads = CPU Cores × (1 + Wait Time / Compute Time)

לחישוב: 4-8 threads
לI/O: 16-32 threads
```

### 8.2 Task Queue Size

- אין הגבלה (dynamic growth)
- בפועל: תלוי בזיכרון
- אפשרות לשדרוג: bounded queue

### 8.3 IPC Overhead

- QLocalSocket: ~0.1ms latency (localhost)
- Payload: 10-100 bytes בממוצע
- Frequency: 
  - Status updates: כל 2 שניות
  - Keep alive: כל 5 שניות

---

## 9. Error Handling

### 9.1 Worker Crash

```
Scenario: Worker מתרסק באמצע עבודה

Detection:
  - QProcess::finished signal
  - Or: Keep Alive timeout

Recovery:
  1. emit processKilled(worker_id)
  2. MainWindow מציג שגיאה
  3. אפשרות להפעיל Worker חדש
```

### 9.2 IPC Failure

```
Scenario: חיבור IPC מתנתק

Detection:
  - QLocalSocket::disconnected signal

Handling:
  - Worker: QCoreApplication::quit()
  - Master: הסרת Worker מהרשימה
```

### 9.3 Task Failure

```
Scenario: משימה זורקת exception

Handling:
  Task::execute() {
      try {
          func_();
          status_ = COMPLETED;
      } catch (...) {
          status_ = FAILED;
      }
  }
```

---

## 10. סיכום טכנולוגיות

| רכיב | טכנולוגיה | מטרה |
|------|-----------|------|
| Multi-Processing | QProcess, QLocalSocket | הפעלת Workers כתהליכים נפרדים |
| Multi-Threading | std::thread, ThreadPool | ביצוע מקבילי של משימות |
| Synchronization | std::mutex, condition_variable | הגנה על משאבים משותפים |
| IPC | QLocalSocket | תקשורת בין תהליכים |
| GUI | Qt Widgets | ממשק משתמש |
| Patterns | Observer, Strategy, Command, Singleton, Factory | ארכיטקטורה נקייה |
| STL | Algorithms, Containers, Smart Pointers | קוד אפקטיבי ובטוח |

---
