#include "Scheduler.h"
#include "TaskFactory.h"
#include <QtTest/QtTest>
#include <thread>

class TestScheduler : public QObject {
    Q_OBJECT

private slots:
    void testFIFOStrategy() {
        auto scheduler = std::make_unique<Scheduler>(2, std::make_unique<FIFOStrategy>());
        
        std::vector<int> execution_order;
        std::mutex order_mutex;
        
        // הוספת משימות עם עיכובים שונים
        for (int i = 0; i < 5; ++i) {
            scheduler->addTask(TaskType::COMPUTATION, 
                [i, &execution_order, &order_mutex]() {
                    std::lock_guard<std::mutex> lock(order_mutex);
                    execution_order.push_back(i);
                }, i);
        }
        
        scheduler->processPendingTasks();
        
        // המתנה לסיום
        std::this_thread::sleep_for(std::chrono::seconds(1));
        
        QVERIFY(execution_order.size() == 5);
        // FIFO - סדר הכנסה
        QCOMPARE(execution_order[0], 0);
    }
    
    void testPriorityStrategy() {
        auto scheduler = std::make_unique<Scheduler>(2, std::make_unique<PriorityStrategy>());
        
        std::vector<int> priorities;
        std::mutex priority_mutex;
        
        // הוספת משימות עם עדיפויות שונות
        scheduler->addTask(TaskType::COMPUTATION, 
            [&priorities, &priority_mutex]() {
                std::lock_guard<std::mutex> lock(priority_mutex);
                priorities.push_back(1);
            }, 1);
            
        scheduler->addTask(TaskType::COMPUTATION, 
            [&priorities, &priority_mutex]() {
                std::lock_guard<std::mutex> lock(priority_mutex);
                priorities.push_back(10);
            }, 10);
            
        scheduler->addTask(TaskType::COMPUTATION, 
            [&priorities, &priority_mutex]() {
                std::lock_guard<std::mutex> lock(priority_mutex);
                priorities.push_back(5);
            }, 5);
        
        scheduler->processPendingTasks();
        
        // המתנה לסיום
        std::this_thread::sleep_for(std::chrono::seconds(1));
        
        QVERIFY(priorities.size() == 3);
        // הגבוהה ביותר ראשונה
        QCOMPARE(priorities[0], 10);
    }
    
    void testShortestTaskFirst() {
        auto scheduler = std::make_unique<Scheduler>(2, 
            std::make_unique<ShortestTaskFirstStrategy>());
        
        std::vector<int> durations;
        std::mutex duration_mutex;
        
        // משימות עם זמנים משוערים שונים
        scheduler->addTask(TaskType::COMPUTATION, 
            [&durations, &duration_mutex]() {
                std::lock_guard<std::mutex> lock(duration_mutex);
                durations.push_back(300);
            }, 0, std::chrono::milliseconds(300));
            
        scheduler->addTask(TaskType::COMPUTATION, 
            [&durations, &duration_mutex]() {
                std::lock_guard<std::mutex> lock(duration_mutex);
                durations.push_back(100);
            }, 0, std::chrono::milliseconds(100));
            
        scheduler->addTask(TaskType::COMPUTATION, 
            [&durations, &duration_mutex]() {
                std::lock_guard<std::mutex> lock(duration_mutex);
                durations.push_back(200);
            }, 0, std::chrono::milliseconds(200));
        
        scheduler->processPendingTasks();
        
        // המתנה לסיום
        std::this_thread::sleep_for(std::chrono::seconds(1));
        
        QVERIFY(durations.size() == 3);
        // הקצרה ביותר ראשונה
        QCOMPARE(durations[0], 100);
    }
    
    void testStrategyChange() {
        auto scheduler = std::make_unique<Scheduler>(2, std::make_unique<FIFOStrategy>());
        
        QCOMPARE(scheduler->getCurrentStrategyName(), QString("FIFO (First In First Out)"));
        
        scheduler->setStrategy(std::make_unique<PriorityStrategy>());
        
        QCOMPARE(scheduler->getCurrentStrategyName(), QString("Priority Based"));
    }
    
    void testTaskCounts() {
        auto scheduler = std::make_unique<Scheduler>(4, std::make_unique<FIFOStrategy>());
        
        // הוספת משימות
        for (int i = 0; i < 10; ++i) {
            scheduler->addTask(TaskType::COMPUTATION, 
                []() { std::this_thread::sleep_for(std::chrono::milliseconds(50)); });
        }
        
        QCOMPARE(scheduler->getPendingTasks(), 10u);
        
        scheduler->processPendingTasks();
        
        // המתנה קצרה
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        
        QVERIFY(scheduler->getActiveTasks() > 0);
        QVERIFY(scheduler->getActiveTasks() <= 4);
    }
};

QTEST_MAIN(TestScheduler)
#include "TestScheduler.moc"
