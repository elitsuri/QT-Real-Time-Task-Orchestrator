#ifndef CHARTWIDGET_H
#define CHARTWIDGET_H

#include <QWidget>
#include <QPainter>
#include <QVector>
#include <deque>

class ChartWidget : public QWidget {
    Q_OBJECT

public:
    explicit ChartWidget(QWidget* parent = nullptr)
        : QWidget(parent)
        , max_data_points_(100)
    {
        setMinimumHeight(200);
    }

    void addDataPoint(double cpu_load, double active_threads, double avg_response) {
        cpu_data_.push_back(cpu_load);
        threads_data_.push_back(active_threads);
        response_data_.push_back(avg_response);
        
        // הגבלת כמות הנתונים
        if (cpu_data_.size() > max_data_points_) {
            cpu_data_.pop_front();
            threads_data_.pop_front();
            response_data_.pop_front();
        }
        
        update();
    }

    void clear() {
        cpu_data_.clear();
        threads_data_.clear();
        response_data_.clear();
        update();
    }

protected:
    void paintEvent(QPaintEvent* event) override {
        Q_UNUSED(event);
        
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        
        // רקע
        painter.fillRect(rect(), Qt::white);
        
        if (cpu_data_.empty()) {
            painter.setPen(Qt::gray);
            painter.drawText(rect(), Qt::AlignCenter, "No data available");
            return;
        }
        
        // מסגרת
        painter.setPen(QPen(Qt::black, 2));
        painter.drawRect(20, 20, width() - 40, height() - 60);
        
        // ציור שלושת הגרפים
        drawChart(painter, cpu_data_, QColor(255, 100, 100), "CPU Load", 
                 QRect(20, 20, width() - 40, (height() - 60) / 3));
        
        drawChart(painter, threads_data_, QColor(100, 100, 255), "Active Threads",
                 QRect(20, 20 + (height() - 60) / 3, width() - 40, (height() - 60) / 3));
        
        drawChart(painter, response_data_, QColor(100, 255, 100), "Avg Response Time",
                 QRect(20, 20 + 2 * (height() - 60) / 3, width() - 40, (height() - 60) / 3));
    }

private:
    void drawChart(QPainter& painter, const std::deque<double>& data, 
                   const QColor& color, const QString& label, const QRect& rect) {
        if (data.empty()) return;
        
        // מציאת מקסימום - שימוש ב-STL algorithm
        double max_val = *std::max_element(data.begin(), data.end());
        if (max_val < 1.0) max_val = 1.0;
        
        // ציור שם הגרף
        painter.setPen(Qt::black);
        painter.drawText(rect.x(), rect.y() - 5, label);
        
        // ציור הגרף
        painter.setPen(QPen(color, 2));
        
        double x_step = static_cast<double>(rect.width()) / (max_data_points_ - 1);
        double y_scale = static_cast<double>(rect.height()) / max_val;
        
        QPointF prev_point;
        bool first = true;
        
        for (size_t i = 0; i < data.size(); ++i) {
            double x = rect.x() + i * x_step;
            double y = rect.bottom() - data[i] * y_scale;
            
            QPointF point(x, y);
            
            if (!first) {
                painter.drawLine(prev_point, point);
            }
            
            prev_point = point;
            first = false;
        }
        
        // ציור ערך נוכחי
        painter.setPen(Qt::black);
        QString current_val = QString::number(data.back(), 'f', 2);
        painter.drawText(rect.right() - 50, rect.y() + 15, current_val);
    }

    std::deque<double> cpu_data_;
    std::deque<double> threads_data_;
    std::deque<double> response_data_;
    size_t max_data_points_;
};

#endif // CHARTWIDGET_H
