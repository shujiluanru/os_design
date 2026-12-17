#pragma once

#include <QWidget>
#include "physical/physical_memory.hpp"

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QSpinBox;
class QStackedWidget;
class QTableWidget;
class MemoryBar;

class PhysicalPanel : public QWidget {
public:
    explicit PhysicalPanel(QWidget* parent = nullptr);

private:
    void applyConfiguration();
    void allocate();
    void release();
    void loadDemo();
    void refresh();
    void log(const QString& message);

    physical::Memory memory_;
    QComboBox* mode_;
    QStackedWidget* configuration_;
    QLineEdit* fixedSizes_;
    QSpinBox* capacity_;
    QComboBox* strategy_;
    QSpinBox* pid_;
    QSpinBox* request_;
    QLabel* status_;
    QLabel* stats_;
    MemoryBar* bar_;
    QTableWidget* table_;
    QPlainTextEdit* log_;
};
