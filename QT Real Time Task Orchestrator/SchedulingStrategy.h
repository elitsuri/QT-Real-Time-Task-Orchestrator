#ifndef SCHEDULINGSTRATEGY_H
#define SCHEDULINGSTRATEGY_H

#include "Task.h"
#include <vector>
#include <algorithm>

// תבנית Strategy - אסטרטגיית תזמון
class SchedulingStrategy {
public:
    virtual ~SchedulingStrategy() = default;
    
    // מיון משימות לפי האסטרטגיה
    virtual void sortTasks(std::vector<TaskPtr>& tasks) = 0;
    
    // שם האסטרטגיה
    virtual std::string getName() const = 0;
};

// FIFO - First In First Out
class FIFOStrategy : public SchedulingStrategy {
public:
    void sortTasks(std::vector<TaskPtr>& tasks) override {
        // FIFO - לא צריך למיין, השארת הסדר המקורי
        // כבר נכנסו לפי סדר
    }
    
    std::string getName() const override {
        return "FIFO (First In First Out)";
    }
};

// Priority Based - לפי עדיפות
class PriorityStrategy : public SchedulingStrategy {
public:
    void sortTasks(std::vector<TaskPtr>& tasks) override {
        // מיון לפי עדיפות (גבוה לנמוך)
        std::sort(tasks.begin(), tasks.end(), 
            [](const TaskPtr& a, const TaskPtr& b) {
                return a->getPriority() > b->getPriority();
            });
    }
    
    std::string getName() const override {
        return "Priority Based";
    }
};

// Shortest Task First
class ShortestTaskFirstStrategy : public SchedulingStrategy {
public:
    void sortTasks(std::vector<TaskPtr>& tasks) override {
        // מיון לפי משך זמן משוער (קצר לארוך)
        std::sort(tasks.begin(), tasks.end(), 
            [](const TaskPtr& a, const TaskPtr& b) {
                return a->getEstimatedDuration() < b->getEstimatedDuration();
            });
    }
    
    std::string getName() const override {
        return "Shortest Task First";
    }
};

// Functor מותאם אישית לדוגמה - מיון לפי סוג המשימה ולאחר מכן עדיפות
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

// אסטרטגיה מורכבת המשתמשת ב-Functor
class TypeAndPriorityStrategy : public SchedulingStrategy {
public:
    void sortTasks(std::vector<TaskPtr>& tasks) override {
        std::sort(tasks.begin(), tasks.end(), TaskTypeAndPriorityComparator());
    }
    
    std::string getName() const override {
        return "Type & Priority";
    }
};

#endif // SCHEDULINGSTRATEGY_H
