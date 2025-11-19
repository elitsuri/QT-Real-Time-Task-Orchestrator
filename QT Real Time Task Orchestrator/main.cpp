#include "MainWindow.h"
#include "Logger.h"
#include <QApplication>

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    
    // הגדרת מידע אפליקציה
    QCoreApplication::setOrganizationName("TaskOrchestrator");
    QCoreApplication::setApplicationName("Real Time Task Orchestrator");
    QCoreApplication::setApplicationVersion("1.0");
    
    // הגדרת לוג
    Logger::getInstance().setLogToConsole(true);
    Logger::getInstance().setLogToFile(true, "orchestrator.log");
    
    LOG_INFO("==================================");
    LOG_INFO("Real Time Task Orchestrator v1.0");
    LOG_INFO("==================================");
    
    MainWindow window;
    window.show();
    
    LOG_INFO("Application started");
    
    int result = app.exec();
    
    LOG_INFO("Application terminated");
    
    return result;
}
