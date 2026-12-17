#include <QApplication>
#include <QFont>
#include <QLabel>
#include <QMainWindow>
#include <QMenuBar>
#include <QMessageBox>
#include <QTabWidget>
#include <QVBoxLayout>

#include "physical_panel.hpp"
#include "virtual_panel.hpp"

int main(int argc, char* argv[]) {
    QApplication application(argc, argv);
    application.setApplicationName(QStringLiteral("内存管理模拟器"));
    application.setStyle("Fusion");
    QFont font = application.font();
    font.setFamilies({QStringLiteral("Microsoft YaHei UI"), QStringLiteral("Noto Sans CJK SC"),
                      QStringLiteral("WenQuanYi Micro Hei"), font.family()});
    font.setPointSize(10);
    application.setFont(font);
    application.setStyleSheet(R"(
        QWidget { color: #233c50; }
        QMainWindow, QTabWidget::pane { background: #f2f5f8; }
        QMenuBar, QMenu { background: #ffffff; }
        QMenuBar::item:selected, QMenu::item:selected { background: #dceaf4; }
        QTabWidget::pane { border: 1px solid #d8e1e8; border-radius: 7px; }
        QTabBar::tab { background: #e4ebf1; padding: 11px 27px; margin-right: 5px;
                      border-top-left-radius: 5px; border-top-right-radius: 5px; }
        QTabBar::tab:selected { background: #ffffff; color: #1e658f; font-weight: bold; }
        QGroupBox { background: #ffffff; border: 1px solid #d8e1e8; border-radius: 7px;
                    margin-top: 11px; padding: 5px 6px 4px; font-weight: bold; }
        QGroupBox::title { subcontrol-origin: margin; left: 13px; padding: 0 4px; color: #29465b; }
        QLabel { font-weight: normal; }
        QLabel#title { color: #19394d; font-size: 24px; font-weight: bold; }
        QLabel#subtitle { color: #61798a; font-size: 13px; }
        QLabel#metrics { background: #edf4f8; color: #253f51; padding: 8px 10px; border-radius: 5px; }
        QLabel#phase { color: #1a6591; padding: 3px; font-weight: bold; }
        QLineEdit, QSpinBox, QComboBox { background: #ffffff; border: 1px solid #bdcbd6;
                                       border-radius: 4px; padding: 5px; min-height: 20px; font-weight: normal; }
        QLineEdit:focus, QSpinBox:focus, QComboBox:focus { border-color: #287ba8; }
        QPushButton { border: 1px solid #b9c9d5; border-radius: 4px; background: #ffffff;
                      padding: 7px 12px; font-weight: normal; }
        QPushButton:hover { background: #eaf2f8; }
        QPushButton[primary="true"] { background: #246d99; color: #ffffff; border-color: #246d99; font-weight: bold; }
        QPushButton[primary="true"]:hover { background: #1b587c; }
        QPushButton:disabled, QComboBox:disabled, QSpinBox:disabled, QLineEdit:disabled {
            background: #eef2f4; color: #89969f; border-color: #d7e0e6; }
        QTableWidget, QPlainTextEdit { background: #ffffff; border: 1px solid #dae2e8;
                                      gridline-color: #e5ebef; font-weight: normal; }
        QHeaderView::section { color: #38596e; background: #eaf1f5; border: 0;
                               border-right: 1px solid #d7e1e8; padding: 4px; font-weight: normal; }
        QTableWidget::item:selected { color: #233c50; background: #dceaf4; }
        QProgressBar { border: 0; background: #e1e9ee; border-radius: 4px; }
        QProgressBar::chunk { border-radius: 4px; background: #2877a2; }
    )");

    QMainWindow window;
    window.setWindowTitle(QStringLiteral("内存管理模拟器 · 操作系统课程设计"));
    window.resize(1200, 880);
    window.setMinimumSize(980, 730);

    auto* central = new QWidget;
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(20, 14, 20, 18);
    auto* title = new QLabel(QStringLiteral("内存管理模拟器"));
    title->setObjectName("title");
    auto* subtitle = new QLabel(QStringLiteral("物理内存分配与虚拟内存页面置换实验"));
    subtitle->setObjectName("subtitle");
    layout->addWidget(title);
    layout->addWidget(subtitle);
    layout->addSpacing(7);
    auto* tabs = new QTabWidget;
    tabs->addTab(new PhysicalPanel, QStringLiteral("物理内存"));
    tabs->addTab(new VirtualPanel, QStringLiteral("虚拟内存"));
    layout->addWidget(tabs, 1);
    window.setCentralWidget(central);

    auto* menu = window.menuBar()->addMenu(QStringLiteral("帮助"));
    auto* help = menu->addAction(QStringLiteral("使用说明"));
    QObject::connect(help, &QAction::triggered, &window, [&window] {
        QMessageBox::information(&window, QStringLiteral("使用说明"), QStringLiteral(
            "内存管理模拟器\n"
            "开发者：操作系统课程设计第 2 题三人小组\n\n"
            "物理内存：选择固定分区或可变分区，输入分区大小或内存容量后应用。"
            "输入 PID 和申请大小进行分配，选择进程或输入 PID 进行回收。可变分区支持首次适应与最佳适应。"
            "碎片示例可演示连续空间不足及相邻空闲分区合并。\n\n"
            "虚拟内存：选择 FIFO 或 LRU，设置物理块数、页面大小，输入页号序列（如 1 2W 3 1）。"
            "W 表示写访问。加载后可单步或自动运行，观察缺页中断、换出、写回、载入、页表变化和缺页率。"
            "调整参数后重新加载，高缺页率示例可快速检验置换过程。\n\n"
            "特色：算法与界面分层，状态可视化，支持两种物理分区模式、两种页面置换算法和可重复实验。"));
    });

    window.show();
    return application.exec();
}
