# Real Time Task Orchestrator

## תיאור הפרויקט

**Real Time Task Orchestrator** הוא פרויקט C++ מתקדם המדגים עבודה עם תהליכים ותהליכונים מרובים, תבניות עיצוב קלאסיות, ממשק גרפי דינמי ב-Qt, ושימוש מתקדם ב-STL.

המערכת מדמה מערכת הפעלה קטנה למטלות, בה:
- **תהליכים (Processes)**: מספר תהליכי Worker רצים כתהליכים אמיתיים במערכת
- **תהליכונים (Threads)**: בתוך כל Worker יש Thread Pool שמטפל במשימות שונות
- **IPC (Inter-Process Communication)**: תקשורת בין תהליך Master ל-Workers באמצעות QLocalSocket
- **ממשק גרפי**: תצוגה בזמן אמת של כל התהליכים, התהליכונים, והמשימות
- **גרפים חיים**: ויזואליזציה של עומס, מספר threads פעילים, וזמני תגובה

---

## ארכיטקטורת המערכת

### תרשים מבנה

```
┌─────────────────────────────────────────────────────────┐
│                    Master Process                        │
│                   (TaskOrchestrator)                     │
│                                                          │
│  ┌───────────────┐      ┌──────────────────────────┐   │
│  │  MainWindow   │◄─────┤ OrchestratorManager      │   │
│  │  (Qt GUI)     │      │ - IPC Server             │   │
│  │               │      │ - ProcessInfo Map        │   │
│  │  ┌─────────┐  │      │ - Command Manager        │   │
│  │  │ Charts  │  │      └──────────────────────────┘   │
│  │  └─────────┘  │               │                      │
│  │  ┌─────────┐  │               │ QLocalSocket         │
│  │  │ Tables  │  │               │                      │
│  │  └─────────┘  │               │                      │
│  └───────────────┘               │                      │
└──────────────────────────────────┼──────────────────────┘
                                   │
         ┌─────────────────────────┼──────────────────────┐
         │                         │                      │
    ┌────▼─────┐             ┌────▼─────┐         ┌─────▼────┐
    │ Worker 1 │             │ Worker 2 │   ...   │ Worker N │
    │ Process  │             │ Process  │         │ Process  │
    │          │             │          │         │          │
    │ ┌──────┐ │             │ ┌──────┐ │         │ ┌──────┐ │
    │ │Sched │ │             │ │Sched │ │         │ │Sched │ │
    │ └───┬──┘ │             │ └───┬──┘ │         │ └───┬──┘ │
    │     │    │             │     │    │         │     │    │
    │ ┌───▼───────────┐      │ ┌───▼───────────┐ │ ┌───▼────┐│
    │ │  Thread Pool  │      │ │  Thread Pool  │ │ │  ...   ││
    │ │               │      │ │               │ │ └────────┘│
    │ │ T1  T2  T3  T4│      │ │ T1  T2  T3  T4│ │          │
    │ └───────────────┘      │ └───────────────┘ │          │
    └────────────────────    └────────────────────┘──────────┘
```

### תהליכים ותהליכונים

#### תהליך Master (TaskOrchestrator)
- **אחריות**: ניהול כל ה-Workers, תצוגת GUI, IPC Server
- **תהליכונים**: 
  - Thread ראשי של Qt (GUI Event Loop)
  - Threads נוספים לעדכון תצוגה
- **תקשורת**: מאזין ל-connections מה-Workers דרך QLocalServer

#### תהליכי Worker (WorkerProcess)
- **אחריות**: הרצת משימות, דיווח סטטוס
- **תהליכונים**:
  - Thread Pool של N threads (מוגדר בזמן יצירה)
  - כל thread מבצע משימות מתור משותף
- **תקשורת**: מתחבר ל-Master דרך QLocalSocket

---

## פרוטוקול IPC

### מבנה הודעה בסיסי

```cpp
struct Message {
    MessageType type;      // 1 byte - סוג ההודעה
    uint32_t payload_size; // 4 bytes - גודל ה-payload
    // payload...           // נתונים נוספים
};
```

### סוגי הודעות

#### מ-Master ל-Worker:
1. **START_WORKER** - התחלת Worker
2. **STOP_WORKER** - עצירת Worker
3. **ADD_TASK** - הוספת משימה חדשה
4. **CHANGE_STRATEGY** - שינוי אסטרטגיית תזמון
5. **REQUEST_STATUS** - בקשת עדכון סטטוס
6. **KEEP_ALIVE** - בדיקת חיבור

#### מ-Worker ל-Master:
1. **WORKER_READY** - Worker מוכן לעבודה
2. **STATUS_UPDATE** - עדכון סטטוס תקופתי
3. **TASK_COMPLETED** - משימה הושלמה
4. **TASK_FAILED** - משימה נכשלה
5. **ERROR** - שגיאה
6. **KEEP_ALIVE_ACK** - אישור Keep Alive

### דוגמת תקשורת

```
Master → Worker: ADD_TASK
  Payload: { task_type: COMPUTATION, priority: 5, duration: 100ms }

Worker → Master: STATUS_UPDATE (כל 2 שניות)
  Payload: { active_threads: 4, pending: 10, completed: 50, ... }

Master → Worker: KEEP_ALIVE (כל 5 שניות)
Worker → Master: KEEP_ALIVE_ACK
```

---

## תבניות עיצוב (Design Patterns)

### 1. Observer Pattern
**מימוש**: Qt Signals & Slots

**היכן**: OrchestratorManager ↔ MainWindow

**בעיה שנפתרת**: עדכון GUI בזמן אמת ללא coupling חזק

**דוגמה**:
```cpp
// OrchestratorManager שולח signals
emit processSpawned(worker_id, name);
emit processStatusUpdated(worker_id);

// MainWindow מאזין
connect(manager_.get(), &OrchestratorManager::processSpawned,
        this, &MainWindow::onProcessSpawned);
```

**למה מתאים למערכת מרובת תהליכים?**
- אירועים אסינכרוניים ממספר תהליכים
- עדכונים תכופים מ-Workers
- הפרדה בין לוגיקה עסקית ל-GUI

### 2. Strategy Pattern
**מימוש**: SchedulingStrategy עם מחלקות נגזרות

**היכן**: Scheduler

**בעיה שנפתרת**: אפשרות לשנות אלגוריתם תזמון בזמן ריצה

**אסטרטגיות זמינות**:
1. **FIFO** - First In First Out (סדר הגעה)
2. **Priority** - לפי עדיפות גבוהה לנמוכה
3. **Shortest Task First** - המשימות הקצרות ביותר קודם
4. **Type & Priority** - קודם לפי סוג, אחר כך לפי עדיפות

**דוגמה**:
```cpp
auto strategy = std::make_unique<PriorityStrategy>();
scheduler_->setStrategy(std::move(strategy));
```

**למה מתאים למערכת מרובת תהליכים?**
- אופטימיזציה שונה לסוגי עומסים שונים
- גמישות במערכת דינמית
- בדיקת ביצועים של אלגוריתמים שונים

### 3. Command Pattern
**מימוש**: Command + CommandManager

**היכן**: פעולות על Workers (Spawn, Kill, וכו')

**בעיה שנפתרת**: Undo/Redo, היסטוריית פעולות

**דוגמה**:
```cpp
class SpawnWorkerCommand : public Command {
    void execute() override { manager_->spawnWorker(...); }
    void undo() override { manager_->killWorker(worker_id_); }
    bool canUndo() const override { return true; }
};

manager_->executeCommand(std::make_shared<SpawnWorkerCommand>(...));
```

**למה מתאים למערכת מרובת תהליכים?**
- שחזור מצב אחרי כישלון Worker
- אפשרות לבטל פעולות כבדות
- לוג ממומש של פעולות

### 4. Singleton Pattern
**מימוש**: Logger (thread-safe C++11)

**היכן**: Logger

**בעיה שנפתרת**: נקודת גישה אחת ללוג מכל התהליכונים

**דוגמה**:
```cpp
class Logger {
public:
    static Logger& getInstance() {
        static Logger instance;  // thread-safe מ-C++11
        return instance;
    }
    
private:
    Logger() = default;
    Logger(const Logger&) = delete;
};

LOG_INFO("Message from any thread");
```

**למה מתאים למערכת מרובת תהליכים?**
- סנכרון כתיבה ללוג ממספר threads
- מניעת race conditions
- ניהול משאב משותף (קובץ לוג)

### 5. Factory Pattern
**מימוש**: TaskFactory

**היכן**: יצירת משימות

**בעיה שנפתרת**: יצירת משימות מסוגים שונים בצורה מרוכזת

**דוגמה**:
```cpp
auto task_func = TaskFactory::createTask(TaskType::COMPUTATION, task_id);
scheduler->addTask(TaskType::COMPUTATION, std::move(task_func));
```

**למה מתאים למערכת מרובת תהליכים?**
- הפרדה בין יצירת משימות לביצוען
- הוספת סוגי משימות חדשים בקלות
- שימוש חוזר בקוד

---

## שימוש ב-STL

### 1. Template Classes

#### ThreadSafeQueue<T>
```cpp
template<typename T>
class ThreadSafeQueue {
    std::queue<T> queue_;
    std::mutex mutex_;
    std::condition_variable condition_;
    // ...
};
```

#### ThreadPool<TaskType>
```cpp
template<typename TaskType>
class ThreadPool {
    ThreadSafeQueue<TaskType> task_queue_;
    std::vector<std::thread> workers_;
    // ...
};
```

### 2. STL Algorithms - דוגמאות שימוש

#### std::sort עם Lambda
```cpp
// מיון משימות לפי עדיפות
std::sort(tasks.begin(), tasks.end(), 
    [](const TaskPtr& a, const TaskPtr& b) {
        return a->getPriority() > b->getPriority();
    });
```

#### std::accumulate לחישוב ממוצע
```cpp
// חישוב זמן ריצה ממוצע
auto total_duration = std::accumulate(tasks.begin(), tasks.end(), 0LL,
    [](long long sum, const TaskPtr& task) {
        return sum + task->getDuration().count();
    });
double avg = static_cast<double>(total_duration) / tasks.size();
```

#### std::transform להמרת נתונים
```cpp
// המרת תהליכים למידע לגרף
std::transform(processes.begin(), processes.end(), 
               std::back_inserter(chart_data),
    [](const ProcessInfoPtr& p) {
        return p->getStatistics().cpu_usage;
    });
```

#### std::partition לסינון
```cpp
// הפרדת משימות שהושלמו
auto completed_end = std::partition(tasks.begin(), tasks.end(),
    [](const TaskPtr& task) {
        return task->getStatus() == TaskStatus::COMPLETED;
    });
```

#### std::remove_if למחיקה מותנית
```cpp
// מחיקת משימות שהסתיימו
tasks.erase(
    std::remove_if(tasks.begin(), tasks.end(),
        [](const TaskPtr& task) {
            return task->getStatus() == TaskStatus::COMPLETED;
        }),
    tasks.end()
);
```

#### std::find_if לחיפוש
```cpp
// מציאת Worker לפי ID
auto it = std::find_if(processes.begin(), processes.end(),
    [worker_id](const auto& pair) {
        return pair.first == worker_id;
    });
```

#### std::for_each לביצוע פעולה
```cpp
// כיבוי כל ה-Workers
std::for_each(processes.begin(), processes.end(),
    [this](auto& pair) {
        killWorker(pair.first);
    });
```

### 3. Functor מותאם אישית

```cpp
class TaskTypeAndPriorityComparator {
public:
    bool operator()(const TaskPtr& a, const TaskPtr& b) const {
        // קודם לפי סוג
        if (a->getType() != b->getType()) {
            return static_cast<int>(a->getType()) < static_cast<int>(b->getType());
        }
        // אחר כך לפי עדיפות
        return a->getPriority() > b->getPriority();
    }
};

// שימוש
std::sort(tasks.begin(), tasks.end(), TaskTypeAndPriorityComparator());
```

### 4. מכולות STL

- **std::vector** - רשימת Workers, משימות
- **std::map** - מיפוי ProcessId → ProcessInfo
- **std::unordered_map** - גישה מהירה למידע
- **std::queue** - תור משימות בסיסי
- **std::deque** - נתוני גרפים
- **std::optional** - try_pop בתור
- **std::variant** - ייצוג תוצאות או שגיאות

---

## מבנה קבצי הפרויקט

```
RealTimeTaskOrchestrator/
├── CMakeLists.txt                    # CMake ראשי
├── README.md                         # תיעוד זה
│
├── include/
│   ├── core/
│   │   ├── ThreadSafeQueue.h        # תור thread-safe
│   │   ├── Task.h                   # הגדרת משימה
│   │   ├── SchedulingStrategy.h     # Strategy Pattern
│   │   ├── ThreadPool.h             # Pool של threads
│   │   ├── Scheduler.h              # מתזמן משימות
│   │   ├── Logger.h                 # Singleton Logger
│   │   ├── TaskFactory.h            # Factory Pattern
│   │   ├── ProcessInfo.h            # מידע על Worker
│   │   ├── Command.h                # Command Pattern
│   │   └── OrchestratorManager.h    # מנהל ראשי
│   │
│   └── gui/
│       ├── MainWindow.h             # חלון ראשי
│       ├── ProcessTableModel.h      # Qt Model
│       └── ChartWidget.h            # וידג'ט גרפים
│
├── src/
│   ├── Main.cpp                     # Entry point ראשי
│   ├── core/
│   │   └── OrchestratorManager.cpp
│   ├── gui/
│   │   └── MainWindow.cpp
│   └── worker/
│       └── WorkerMain.cpp           # Entry point Worker
│
└── tests/
    ├── CMakeLists.txt
    ├── TestThreadSafeQueue.cpp
    ├── TestScheduler.cpp
    └── TestStatistics.cpp
```

---

## הרצה ובנייה

### דרישות מערכת

**Windows**:
- Visual Studio 2019 ומעלה / MinGW-w64
- Qt 6.x או Qt 5.15+
- CMake 3.16+

**Linux**:
- GCC 10+ / Clang 12+
- Qt 6.x או Qt 5.15+
- CMake 3.16+
- build-essential

### התקנת Qt

**Windows**:
1. הורד את Qt Online Installer מ-https://www.qt.io/download
2. התקן Qt 6.x עם MSVC או MinGW
3. הוסף את Qt לסביבת המערכת:
   ```
   SET Qt6_DIR=C:\Qt\6.x\msvc2019_64\lib\cmake\Qt6
   ```

**Linux (Ubuntu/Debian)**:
```bash
sudo apt-get update
sudo apt-get install qt6-base-dev qt6-tools-dev cmake build-essential
```

### בנייה בWindows (Visual Studio)

#### שלב 1: יצירת Solution

```cmd
cd RealTimeTaskOrchestrator
mkdir build
cd build
cmake .. -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH="C:\Qt\6.x\msvc2019_64"
```

#### שלב 2: פתיחה ב-Visual Studio

```cmd
start RealTimeTaskOrchestrator.sln
```

או לחלופין, פתח את הקובץ:
```
RealTimeTaskOrchestrator\build\RealTimeTaskOrchestrator.sln
```

ב-Visual Studio.

#### שלב 3: בנייה

- בחר **Debug** או **Release** configuration
- לחץ **Build → Build Solution** (F7)

#### שלב 4: הרצה

- הפעל את **TaskOrchestrator** (F5)
- או לחלופין:
```cmd
cd Debug
TaskOrchestrator.exe
```

### בנייה ב-Linux

```bash
cd RealTimeTaskOrchestrator
mkdir build && cd build
cmake ..
make -j$(nproc)
```

### בנייה עם בדיקות

```bash
cmake .. -DBUILD_TESTS=ON
make -j$(nproc)
ctest --output-on-failure
```

---

## שימוש באפליקציה

### 1. הפעלת Worker חדש

1. הגדר מספר Threads (1-16)
2. בחר אסטרטגיית תזמון
3. לחץ **Spawn Worker**

### 2. שליחת משימות

1. בחר Worker ברשימה
2. בחר סוג משימה (Computation, Data Processing, וכו')
3. הגדר עדיפות (0-10)
4. לחץ **Send Task**

### 3. צפייה בסטטיסטיקות

- **טבלה**: מציגה מידע מפורט על כל Worker
- **גרפים**: 
  - עומס CPU
  - מספר Threads פעילים
  - זמן תגובה ממוצע

### 4. שינוי אסטרטגיה

1. בחר Worker
2. שנה את Strategy בComboBox
3. לחץ **Change Strategy**

### 5. Undo/Redo

- **Ctrl+Z**: ביטול פעולה אחרונה
- **Ctrl+Y**: ביצוע מחדש

---

## בדיקות יחידה

### הרצת הבדיקות

```bash
cd build
ctest --output-on-failure
```

### בדיקות זמינות

1. **TestThreadSafeQueue**: בדיקת תור thread-safe
   - Push/Pop בסיסי
   - Try Pop
   - עבודה עם threads מרובים
   - Shutdown

2. **TestScheduler**: בדיקת Scheduler
   - אסטרטגיות תזמון שונות
   - החלפת אסטרטגיה
   - ספירת משימות

3. **TestStatistics**: בדיקות סטטיסטיות
   - חישוב משכי זמן
   - ממוצעים, מינימום, מקסימום
   - סינון וקיבוץ משימות
   - שימוש ב-STL algorithms

---

## שדרוגים עתידיים

### 1. לוג מתקדם לקבצים
- רוטציה אוטומטית של קבצי לוג
- רמות חומרה שונות לפי Worker
- דחיסת קבצי לוג ישנים

### 2. שמירת קונפיגורציה
```json
{
  "workers": [
    {
      "id": 1,
      "threads": 4,
      "strategy": "Priority"
    }
  ],
  "tasks": [...]
}
```

### 3. Monitoring מרחוק
- שרת TCP לניטור
- Dashboard Web
- Metrics ב-Prometheus format

### 4. תמיכה ב-Distributed Workers
- Workers במכונות שונות
- Load balancing
- Fault tolerance

### 5. Plugin System
- הוספת סוגי משימות חיצוניים
- Custom Strategies
- External Monitors

### 6. Database Integration
- SQLite לשמירת היסטוריה
- PostgreSQL למערכת גדולה
- TimeSeries DB למדדים

---

## פתרון בעיות נפוצות

### בעיה: Qt לא נמצא
**פתרון**:
```bash
export Qt6_DIR=/path/to/Qt/6.x/gcc_64/lib/cmake/Qt6
```

### בעיה: WorkerProcess לא נמצא
**וודא** ש-WorkerProcess נבנה ומועתק לתיקיית TaskOrchestrator

### בעיה: שגיאת חיבור IPC
**סיבה אפשרית**: 
- Firewall חוסם QLocalSocket
- שם שרת כבר תפוס

**פתרון**: הפעל מחדש את האפליקציה

---

## רישיון

פרויקט לימודי - ללא רישיון מסחרי.

---

## יוצר

פרויקט דוגמה ל-C++ מתקדם עם Qt ו-STL.

**טכנולוגיות**:
- C++20
- Qt 6
- CMake
- STL
- Threading
- IPC
- Design Patterns

---
