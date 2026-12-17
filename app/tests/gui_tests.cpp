#include "physical_panel.hpp"
#include "virtual_panel.hpp"

#include <cstdlib>
#include <iostream>
#include <QApplication>
#include <QComboBox>
#include <QEventLoop>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTimer>

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

template <typename T>
T* widget(QWidget& panel, const char* name) {
    auto* child = panel.findChild<T*>(name);
    check(child != nullptr, name);
    return child;
}

void testPhysical() {
    PhysicalPanel panel;
    widget<QPushButton>(panel, "fragmentationDemo")->click();
    auto* table = widget<QTableWidget>(panel, "partitionTable");
    auto* log = widget<QPlainTextEdit>(panel, "physicalLog");
    check(table->rowCount() == 5, "fragmentation demo shows five alternating blocks");
    widget<QPushButton>(panel, "allocateProcess")->click();
    check(log->toPlainText().contains(QStringLiteral("分区不足")), "allocation failure is reported in GUI");
    widget<QSpinBox>(panel, "processId")->setValue(2);
    widget<QPushButton>(panel, "releaseProcess")->click();
    check(table->rowCount() == 3 && table->item(0, 1)->text() == "60", "recovery displays merged hole");
    widget<QSpinBox>(panel, "processId")->setValue(5);
    widget<QPushButton>(panel, "allocateProcess")->click();
    check(table->item(0, 2)->text() == "P5", "merged block allows new process to allocate");

    widget<QComboBox>(panel, "partitionMode")->setCurrentIndex(0);
    widget<QLineEdit>(panel, "fixedSizes")->setText("64, 128");
    widget<QPushButton>(panel, "applyPhysical")->click();
    widget<QSpinBox>(panel, "requestSize")->setValue(60);
    widget<QPushButton>(panel, "allocateProcess")->click();
    check(table->rowCount() == 2 && table->item(0, 4)->text() == "4", "fixed configuration and internal fragmentation appear");
}

void testVirtual() {
    VirtualPanel panel;
    widget<QPushButton>(panel, "highFaultDemo")->click();
    widget<QSpinBox>(panel, "animationDuration")->setValue(200);
    auto* progress = widget<QProgressBar>(panel, "accessProgress");
    auto* frames = widget<QTableWidget>(panel, "frameTable");
    auto* table = widget<QTableWidget>(panel, "pageTable");

    QEventLoop loop;
    QTimer deadline;
    deadline.setSingleShot(true);
    QObject::connect(&deadline, &QTimer::timeout, &loop, &QEventLoop::quit);
    QObject::connect(progress, &QProgressBar::valueChanged, &loop, [&](int value) {
        if (value == progress->maximum()) {
            loop.quit();
        }
    });
    widget<QPushButton>(panel, "runVirtual")->click();
    check(progress->value() == 0 && frames->item(0, 1)->text() == QStringLiteral("空闲"),
          "first animation phase shows the old frame contents");
    deadline.start(4000);
    loop.exec();
    check(progress->value() == 6, "automatic animation completes all accesses");
    check(table->rowCount() == 6, "previously accessed pages remain in page table");
    check(table->item(0, 2)->text() == "0" && table->item(5, 2)->text() == "1" &&
          table->item(5, 3)->text() == "1", "page table shows invalid and dirty entries");
    check(frames->item(0, 1)->text() == "5", "physical frame contains the last loaded page");
    const auto log = widget<QPlainTextEdit>(panel, "virtualLog")->toPlainText();
    check(log.count(QStringLiteral("脏页写回")) == 5, "five dirty write-backs are animated and logged");
}

int main(int argc, char* argv[]) {
    QApplication application(argc, argv);
    testPhysical();
    testVirtual();
    std::cout << "GUI integration tests passed.\n";
}
