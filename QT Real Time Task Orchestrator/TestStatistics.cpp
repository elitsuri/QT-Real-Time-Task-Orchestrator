#include "Task.h"
#include "ProcessInfo.h"
#include <QtTest/QtTest>
#include <vector>
#include <algorithm>
#include <numeric>

class TestStatistics : public QObject {
    Q_OBJECT

private slots:
    void testTaskDurationCalculation() {
        Task task(1, TaskType::COMPUTATION, 
            []() { std::this_thread::sleep_for(std::chrono::milliseconds(100)); });
        
        QCOMPARE(task.getStatus(), TaskStatus::PENDING);
        
        task.execute();
        
        QCOMPARE(task.getStatus(), TaskStatus::COMPLETED);
        QVERIFY(task.getDuration().count() >= 100);
        QVERIFY(task.getDuration().count() < 200);  // בערך 100ms
    }
    
    void testAverageDuration() {
        std::vector<TaskPtr> tasks;
        
        for (int i = 0; i < 10; ++i) {
            auto task = std::make_shared<Task>(i, TaskType::COMPUTATION,
                [i]() { 
                    std::this_thread::sleep_for(std::chrono::milliseconds(10 * (i + 1))); 
                });
            task->execute();
            tasks.push_back(task);
        }
        
        // חישוב ממוצע באמצעות accumulate
        auto total_duration = std::accumulate(tasks.begin(), tasks.end(), 0LL,
            [](long long sum, const TaskPtr& task) {
                return sum + task->getDuration().count();
            });
        
        double avg = static_cast<double>(total_duration) / tasks.size();
        
        // הממוצע צריך להיות בערך 55ms (1+2+3+...+10) * 10 / 10
        QVERIFY(avg >= 50.0 && avg <= 60.0);
    }
    
    void testMinMaxDuration() {
        std::vector<TaskPtr> tasks;
        
        std::vector<int> durations = {50, 100, 25, 200, 75};
        
        for (size_t i = 0; i < durations.size(); ++i) {
            auto task = std::make_shared<Task>(i, TaskType::COMPUTATION,
                [duration = durations[i]]() { 
                    std::this_thread::sleep_for(std::chrono::milliseconds(duration)); 
                });
            task->execute();
            tasks.push_back(task);
        }
        
        // מציאת מקסימום ומינימום
        auto max_task = std::max_element(tasks.begin(), tasks.end(),
            [](const TaskPtr& a, const TaskPtr& b) {
                return a->getDuration() < b->getDuration();
            });
        
        auto min_task = std::min_element(tasks.begin(), tasks.end(),
            [](const TaskPtr& a, const TaskPtr& b) {
                return a->getDuration() < b->getDuration();
            });
        
        QVERIFY((*max_task)->getDuration().count() >= 200);
        QVERIFY((*min_task)->getDuration().count() >= 25 && 
                (*min_task)->getDuration().count() < 30);
    }
    
    void testTaskFiltering() {
        std::vector<TaskPtr> tasks;
        
        // יצירת משימות עם סטטוסים שונים
        for (int i = 0; i < 10; ++i) {
            auto task = std::make_shared<Task>(i, TaskType::COMPUTATION, []() {});
            
            if (i < 5) {
                task->execute();  // COMPLETED
            }
            
            tasks.push_back(task);
        }
        
        // סינון משימות שהסתיימו - partition
        auto completed_end = std::partition(tasks.begin(), tasks.end(),
            [](const TaskPtr& task) {
                return task->getStatus() == TaskStatus::COMPLETED;
            });
        
        size_t completed_count = std::distance(tasks.begin(), completed_end);
        
        QCOMPARE(completed_count, 5u);
    }
    
    void testTaskTypeGrouping() {
        std::vector<TaskPtr> tasks;
        
        // יצירת משימות מסוגים שונים
        for (int i = 0; i < 15; ++i) {
            TaskType type = static_cast<TaskType>(i % 3);
            auto task = std::make_shared<Task>(i, type, []() {});
            tasks.push_back(task);
        }
        
        // ספירת משימות לפי סוג
        auto computation_count = std::count_if(tasks.begin(), tasks.end(),
            [](const TaskPtr& task) {
                return task->getType() == TaskType::COMPUTATION;
            });
        
        QCOMPARE(computation_count, 5);
        
        // מיון לפי סוג
        std::sort(tasks.begin(), tasks.end(),
            [](const TaskPtr& a, const TaskPtr& b) {
                return static_cast<int>(a->getType()) < static_cast<int>(b->getType());
            });
        
        // בדיקה שהסוג הראשון הוא הנמוך ביותר
        QCOMPARE(tasks.front()->getType(), TaskType::COMPUTATION);
    }
    
    void testProcessStatistics() {
        ProcessStatistics stats;
        
        stats.active_threads = 4;
        stats.pending_tasks = 10;
        stats.completed_tasks = 100;
        stats.failed_tasks = 2;
        stats.avg_task_duration_ms = 125.5;
        
        QCOMPARE(stats.active_threads, 4u);
        QCOMPARE(stats.completed_tasks, 100u);
        QCOMPARE(stats.failed_tasks, 2u);
        QCOMPARE(stats.avg_task_duration_ms, 125.5);
        
        // סה"כ משימות
        size_t total = stats.completed_tasks + stats.failed_tasks + stats.pending_tasks;
        QCOMPARE(total, 112u);
    }
    
    void testTransformTaskData() {
        std::vector<TaskPtr> tasks;
        
        for (int i = 0; i < 5; ++i) {
            auto task = std::make_shared<Task>(i, TaskType::COMPUTATION,
                [i]() { 
                    std::this_thread::sleep_for(std::chrono::milliseconds(10 * (i + 1))); 
                });
            task->execute();
            tasks.push_back(task);
        }
        
        // המרת משימות למשכי זמן
        std::vector<double> durations;
        std::transform(tasks.begin(), tasks.end(), std::back_inserter(durations),
            [](const TaskPtr& task) {
                return static_cast<double>(task->getDuration().count());
            });
        
        QCOMPARE(durations.size(), tasks.size());
        QVERIFY(durations[0] > 0.0);
    }
};

QTEST_MAIN(TestStatistics)
#include "TestStatistics.moc"
