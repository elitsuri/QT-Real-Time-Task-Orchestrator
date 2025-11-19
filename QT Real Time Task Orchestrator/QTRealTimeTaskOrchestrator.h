#pragma once

#include <QtWidgets/QMainWindow>
#include "ui_QTRealTimeTaskOrchestrator.h"

class QTRealTimeTaskOrchestrator : public QMainWindow
{
    Q_OBJECT

public:
    QTRealTimeTaskOrchestrator(QWidget *parent = nullptr);
    ~QTRealTimeTaskOrchestrator();

private:
    Ui::QTRealTimeTaskOrchestratorClass ui;
};

