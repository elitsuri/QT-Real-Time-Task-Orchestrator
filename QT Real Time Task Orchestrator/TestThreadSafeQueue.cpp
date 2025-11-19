#include "ThreadSafeQueue.h"
#include <QtTest/QtTest>
#include <thread>
#include <vector>

class TestThreadSafeQueue : public QObject {
    Q_OBJECT

private slots:
    void testPushPop() {
        ThreadSafeQueue<int> queue;
        
        queue.push(1);
        queue.push(2);
        queue.push(3);
        
        QCOMPARE(queue.size(), 3u);
        QCOMPARE(queue.pop(), 1);
        QCOMPARE(queue.pop(), 2);
        QCOMPARE(queue.pop(), 3);
        QVERIFY(queue.empty());
    }
    
    void testTryPop() {
        ThreadSafeQueue<int> queue;
        
        auto result = queue.try_pop();
        QVERIFY(!result.has_value());
        
        queue.push(42);
        result = queue.try_pop();
        QVERIFY(result.has_value());
        QCOMPARE(*result, 42);
    }
    
    void testMultiThreaded() {
        ThreadSafeQueue<int> queue;
        const int num_producers = 4;
        const int num_consumers = 4;
        const int items_per_producer = 1000;
        
        std::atomic<int> total_consumed(0);
        std::vector<std::thread> producers;
        std::vector<std::thread> consumers;
        
        // יצרנים
        for (int i = 0; i < num_producers; ++i) {
            producers.emplace_back([&queue, items_per_producer, i]() {
                for (int j = 0; j < items_per_producer; ++j) {
                    queue.push(i * items_per_producer + j);
                }
            });
        }
        
        // צרכנים
        for (int i = 0; i < num_consumers; ++i) {
            consumers.emplace_back([&queue, &total_consumed]() {
                while (true) {
                    auto item = queue.try_pop();
                    if (item.has_value()) {
                        ++total_consumed;
                    } else {
                        std::this_thread::sleep_for(std::chrono::milliseconds(1));
                    }
                    
                    if (queue.empty() && total_consumed >= 4000) {
                        break;
                    }
                }
            });
        }
        
        // המתנה לסיום
        for (auto& t : producers) t.join();
        for (auto& t : consumers) t.join();
        
        QCOMPARE(total_consumed.load(), num_producers * items_per_producer);
    }
    
    void testShutdown() {
        ThreadSafeQueue<int> queue;
        
        std::thread t([&queue]() {
            try {
                queue.pop();  // חוסם
                QFAIL("Should have thrown exception");
            } catch (const std::runtime_error&) {
                // מצופה
            }
        });
        
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        queue.shutdown();
        t.join();
    }
};

QTEST_MAIN(TestThreadSafeQueue)
#include "TestThreadSafeQueue.moc"
