#pragma once

#include <QWidget>
#include <optional>
#include <vector>
#include "vm/pager.hpp"

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTimer;

class VirtualPanel : public QWidget {
public:
    explicit VirtualPanel(QWidget* parent = nullptr);

private:
    bool loadSequence();
    void loadHighFaultDemo();
    void startAuto();
    void pause();
    void step();
    void finishStep();
    void render(std::optional<std::size_t> highlighted = {});
    void refreshControls();
    void highlightFrame(std::size_t frame, const QColor& color);

    vm::Pager pager_;
    std::vector<vm::Access> sequence_;
    std::size_t position_{};
    std::optional<vm::AccessResult> pending_;
    bool autoRunning_{};
    bool configurationChanged_{};
    QTimer* nextTimer_;
    QTimer* animationTimer_;
    QComboBox* algorithm_;
    QSpinBox* frameCount_;
    QSpinBox* pageSize_;
    QSpinBox* speed_;
    QLineEdit* input_;
    QPushButton* load_;
    QPushButton* demo_;
    QPushButton* step_;
    QPushButton* run_;
    QPushButton* pause_;
    QLabel* metrics_;
    QLabel* phase_;
    QLabel* progressText_;
    QProgressBar* progress_;
    QTableWidget* frameTable_;
    QTableWidget* pageTable_;
    QPlainTextEdit* log_;
};
