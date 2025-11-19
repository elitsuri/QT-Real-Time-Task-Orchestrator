#ifndef TASKFACTORY_H
#define TASKFACTORY_H

#include "Task.h"
#include "Logger.h"

#include <vector>
#include <algorithm>
#include <numeric>
#include <random>
#include <thread>
#include <chrono>
#include <cmath>

class TaskFactory {
public:
    static Task::TaskFunction createComputationTask(int task_id) {
        return [task_id]() {
            LOG_INFO("Task " + std::to_string(task_id) + ": Starting computation");

            volatile double result = 0.0;
            for (int i = 0; i < 10'000'000; ++i) {
                result += std::sin(i) * std::cos(i * 0.5);
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(100 + (task_id % 100)));
            LOG_INFO("Task " + std::to_string(task_id) + ": Computation finished");
            };
    }

    static Task::TaskFunction createDataProcessingTask(int task_id) {
        return [task_id]() {
            LOG_INFO("Task " + std::to_string(task_id) + ": Starting data processing");

            std::vector<int> data(10000);
            std::generate(data.begin(), data.end(), std::rand);
            std::sort(data.begin(), data.end());

            long long sum = std::accumulate(data.begin(), data.end(), 0LL);
            double avg = static_cast<double>(sum) / static_cast<double>(data.size());

            std::this_thread::sleep_for(std::chrono::milliseconds(150 + (task_id % 150)));

            LOG_INFO("Task " + std::to_string(task_id) +
                ": Data processing completed. Average: " + std::to_string(avg));
            };
    }

    static Task::TaskFunction createSensorSimulationTask(int task_id) {
        return [task_id]() {
            LOG_INFO("Task " + std::to_string(task_id) + ": Starting sensor simulation");

            std::mt19937 rng(static_cast<unsigned>(std::random_device{}()));
            std::normal_distribution<double> dist(0.0, 1.0);

            for (int i = 0; i < 1000; ++i) {
                double value = dist(rng);
                (void)value;
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }

            LOG_INFO("Task " + std::to_string(task_id) + ": Sensor simulation completed");
            };
    }

    static Task::TaskFunction createLoggingTask(int task_id) {
        return [task_id]() {
            LOG_INFO("Task " + std::to_string(task_id) + ": Logging task started");
            for (int i = 0; i < 5; ++i) {
                LOG_DEBUG("Task " + std::to_string(task_id) +
                    ": log entry " + std::to_string(i));
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            LOG_INFO("Task " + std::to_string(task_id) + ": Logging task finished");
            };
    }

    static Task::TaskFunction createNetworkTask(int task_id) {
        return [task_id]() {
            LOG_INFO("Task " + std::to_string(task_id) + ": Simulating network I/O");
            std::this_thread::sleep_for(std::chrono::milliseconds(100 + (task_id % 200)));
            LOG_INFO("Task " + std::to_string(task_id) + ": Network I/O finished");
            };
    }

    // פונקציה מאוחדת שה Worker משתמש בה
    static Task::TaskFunction createTask(TaskType type, int task_id) {
        switch (type) {
        case TaskType::COMPUTATION:
            return createComputationTask(task_id);
        case TaskType::DATA_PROCESSING:
            return createDataProcessingTask(task_id);
        case TaskType::SENSOR_SIMULATION:
            return createSensorSimulationTask(task_id);
        case TaskType::LOGGING:
            return createLoggingTask(task_id);
        case TaskType::NETWORK_IO:
        default:
            return createNetworkTask(task_id);
        }
    }
};

#endif // TASKFACTORY_H
