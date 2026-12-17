#include "virtual_panel.hpp"

#include <QComboBox>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

namespace {

QString number(std::uint64_t value) {
    return QString::number(static_cast<qulonglong>(value));
}

QString accessName(vm::Access access) {
    return QStringLiteral("页 %1（%2）").arg(access.page).arg(access.write ? QStringLiteral("写") : QStringLiteral("读"));
}

QTableWidget* makeTable(const QStringList& headings) {
    auto* table = new QTableWidget(0, static_cast<int>(headings.size()));
    table->setHorizontalHeaderLabels(headings);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->verticalHeader()->hide();
    table->verticalHeader()->setDefaultSectionSize(28);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionMode(QAbstractItemView::NoSelection);
    return table;
}

void setRow(QTableWidget* table, int row, const QStringList& values) {
    for (int column = 0; column < values.size(); ++column) {
        auto* item = new QTableWidgetItem(values[column]);
        item->setTextAlignment(Qt::AlignCenter);
        item->setToolTip(values[column]);
        table->setItem(row, column, item);
    }
}

QString addressRange(std::uint64_t page, std::uint32_t pageSize) {
    const auto start = page * pageSize;
    return number(start) + "–" + number(start + pageSize - 1);
}

} // namespace

VirtualPanel::VirtualPanel(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 16, 18, 16);
    layout->setSpacing(12);

    auto* config = new QGroupBox(QStringLiteral("分页配置"));
    auto* configRow = new QHBoxLayout(config);
    algorithm_ = new QComboBox;
    algorithm_->addItems({QStringLiteral("FIFO 先进先出"), QStringLiteral("LRU 最近最久未使用")});
    frameCount_ = new QSpinBox;
    frameCount_->setRange(1, 64);
    frameCount_->setValue(3);
    pageSize_ = new QSpinBox;
    pageSize_->setRange(1, 1048576);
    pageSize_->setValue(4096);
    pageSize_->setSuffix(QStringLiteral(" B"));
    speed_ = new QSpinBox;
    speed_->setObjectName("animationDuration");
    speed_->setRange(200, 2000);
    speed_->setSingleStep(100);
    speed_->setValue(900);
    speed_->setSuffix(QStringLiteral(" ms"));
    configRow->addWidget(new QLabel(QStringLiteral("置换算法")));
    configRow->addWidget(algorithm_, 1);
    configRow->addWidget(new QLabel(QStringLiteral("物理块数")));
    configRow->addWidget(frameCount_);
    configRow->addWidget(new QLabel(QStringLiteral("页面大小")));
    configRow->addWidget(pageSize_);
    configRow->addWidget(new QLabel(QStringLiteral("每步动画时间")));
    configRow->addWidget(speed_);
    layout->addWidget(config);

    auto* inputGroup = new QGroupBox(QStringLiteral("页面访问序列"));
    auto* inputLayout = new QVBoxLayout(inputGroup);
    auto* inputRow = new QHBoxLayout;
    input_ = new QLineEdit(QStringLiteral("7 0 1 2 0 3 0 4 2 3 0 3 2"));
    input_->setPlaceholderText(QStringLiteral("例如 1 2W 3 1，W 表示写访问"));
    load_ = new QPushButton(QStringLiteral("加载 / 重置"));
    demo_ = new QPushButton(QStringLiteral("高缺页率示例"));
    demo_->setObjectName("highFaultDemo");
    inputRow->addWidget(input_, 1);
    inputRow->addWidget(load_);
    inputRow->addWidget(demo_);
    inputLayout->addLayout(inputRow);
    auto* actions = new QHBoxLayout;
    actions->addWidget(new QLabel(QStringLiteral("页号以空格或逗号分隔，默认读，后缀 W 表示写。")), 1);
    step_ = new QPushButton(QStringLiteral("单步"));
    run_ = new QPushButton(QStringLiteral("自动运行"));
    run_->setObjectName("runVirtual");
    run_->setProperty("primary", true);
    pause_ = new QPushButton(QStringLiteral("暂停"));
    actions->addWidget(step_);
    actions->addWidget(run_);
    actions->addWidget(pause_);
    inputLayout->addLayout(actions);
    layout->addWidget(inputGroup);

    auto* overview = new QGroupBox(QStringLiteral("模拟进度与统计"));
    auto* overviewLayout = new QVBoxLayout(overview);
    metrics_ = new QLabel;
    metrics_->setObjectName("metrics");
    metrics_->setWordWrap(true);
    phase_ = new QLabel;
    phase_->setObjectName("phase");
    phase_->setWordWrap(true);
    auto* progressRow = new QHBoxLayout;
    progressText_ = new QLabel;
    progress_ = new QProgressBar;
    progress_->setObjectName("accessProgress");
    progress_->setTextVisible(false);
    progress_->setMinimumHeight(9);
    progressRow->addWidget(progressText_);
    progressRow->addWidget(progress_, 1);
    overviewLayout->addWidget(metrics_);
    overviewLayout->addWidget(phase_);
    overviewLayout->addLayout(progressRow);
    layout->addWidget(overview);

    auto* details = new QHBoxLayout;
    auto* framesGroup = new QGroupBox(QStringLiteral("物理块映射  ·  绿色当前块 / 橙色缺页处理"));
    auto* framesLayout = new QVBoxLayout(framesGroup);
    frameTable_ = makeTable({QStringLiteral("块号"), QStringLiteral("当前页"), QStringLiteral("有效地址范围 B"),
                             QStringLiteral("装入时刻"), QStringLiteral("最近访问")});
    frameTable_->setObjectName("frameTable");
    framesLayout->addWidget(frameTable_);
    auto* tableGroup = new QGroupBox(QStringLiteral("页表  ·  V 有效位 / M 修改位"));
    auto* tableLayout = new QVBoxLayout(tableGroup);
    pageTable_ = makeTable({QStringLiteral("页号"), QStringLiteral("物理块号"), QStringLiteral("V"),
                            QStringLiteral("M"), QStringLiteral("虚拟地址范围 B")});
    pageTable_->setObjectName("pageTable");
    tableLayout->addWidget(pageTable_);
    details->addWidget(framesGroup, 1);
    details->addWidget(tableGroup, 1);
    layout->addLayout(details, 3);

    auto* historyGroup = new QGroupBox(QStringLiteral("访问 / 中断 / 置换记录"));
    auto* historyLayout = new QVBoxLayout(historyGroup);
    log_ = new QPlainTextEdit;
    log_->setObjectName("virtualLog");
    log_->setReadOnly(true);
    log_->setMinimumHeight(54);
    log_->setMaximumBlockCount(1500);
    historyLayout->addWidget(log_);
    layout->addWidget(historyGroup, 1);

    nextTimer_ = new QTimer(this);
    nextTimer_->setSingleShot(true);
    animationTimer_ = new QTimer(this);
    animationTimer_->setSingleShot(true);
    connect(nextTimer_, &QTimer::timeout, this, &VirtualPanel::step);
    connect(animationTimer_, &QTimer::timeout, this, &VirtualPanel::finishStep);
    connect(load_, &QPushButton::clicked, this, &VirtualPanel::loadSequence);
    connect(demo_, &QPushButton::clicked, this, &VirtualPanel::loadHighFaultDemo);
    connect(step_, &QPushButton::clicked, this, &VirtualPanel::step);
    connect(run_, &QPushButton::clicked, this, &VirtualPanel::startAuto);
    connect(pause_, &QPushButton::clicked, this, &VirtualPanel::pause);

    const auto markChanged = [this] {
        configurationChanged_ = true;
        phase_->setText(QStringLiteral("参数或序列已修改，请点击“加载 / 重置”开始新实验。"));
        refreshControls();
    };
    connect(input_, &QLineEdit::textChanged, this, markChanged);
    connect(algorithm_, qOverload<int>(&QComboBox::currentIndexChanged), this, markChanged);
    connect(frameCount_, qOverload<int>(&QSpinBox::valueChanged), this, markChanged);
    connect(pageSize_, qOverload<int>(&QSpinBox::valueChanged), this, markChanged);
    loadSequence();
}

bool VirtualPanel::loadSequence() {
    const QStringList tokens = input_->text().trimmed().split(QRegularExpression(QStringLiteral("[,，\\s]+")), Qt::SkipEmptyParts);
    const QRegularExpression syntax(QStringLiteral("^([0-9]+)([rRwW]?)$"));
    std::vector<vm::Access> parsed;
    if (tokens.isEmpty() || tokens.size() > 2000) {
        phase_->setText(QStringLiteral("请输入 1–2000 次页面访问。"));
        return false;
    }
    for (const auto& token : tokens) {
        const auto match = syntax.match(token);
        bool ok = false;
        const int page = match.captured(1).toInt(&ok);
        if (!match.hasMatch() || !ok) {
            phase_->setText(QStringLiteral("无效页面访问：%1。使用非负页号，可附加 R 或 W。").arg(token));
            return false;
        }
        parsed.push_back({page, match.captured(2).compare("w", Qt::CaseInsensitive) == 0});
    }

    const auto algorithm = algorithm_->currentIndex() == 0 ? vm::Algorithm::FIFO : vm::Algorithm::LRU;
    pager_.reset(static_cast<std::size_t>(frameCount_->value()), static_cast<std::uint32_t>(pageSize_->value()), algorithm);
    sequence_ = std::move(parsed);
    position_ = 0;
    configurationChanged_ = false;
    log_->clear();
    phase_->setText(QStringLiteral("序列已加载，点击单步或自动运行开始访问。"));
    render();
    refreshControls();
    return true;
}

void VirtualPanel::loadHighFaultDemo() {
    frameCount_->setValue(1);
    input_->setText(QStringLiteral("0W 1W 2W 3W 4W 5W"));
    if (loadSequence()) {
        log_->appendPlainText(QStringLiteral("高缺页率测试：1 个物理块，访问 6 个不同的写页面，预期缺页率 100%，写回 5 次。"));
    }
}

void VirtualPanel::startAuto() {
    autoRunning_ = true;
    step();
}

void VirtualPanel::pause() {
    autoRunning_ = false;
    nextTimer_->stop();
    if (!pending_) {
        phase_->setText(QStringLiteral("已暂停，点击单步或自动运行继续。"));
    }
    refreshControls();
}

void VirtualPanel::step() {
    if (configurationChanged_ || pending_ || position_ >= sequence_.size()) {
        autoRunning_ = false;
        refreshControls();
        return;
    }
    pending_ = pager_.access(sequence_[position_]);
    const auto& result = *pending_;
    const auto prefix = QStringLiteral("第 %1 步 · %2").arg(number(position_ + 1), accessName(result.access));
    QString message;
    if (!result.fault) {
        message = prefix + QStringLiteral(" → 命中物理块 %1").arg(number(result.frame));
        highlightFrame(result.frame, QColor("#cce2f8"));
    } else if (result.evictedPage) {
        message = prefix + QStringLiteral(" → 缺页中断 → 换出页 %1").arg(*result.evictedPage);
        if (result.writeBack) {
            message += QStringLiteral("（脏页写回）");
        }
        highlightFrame(result.frame, QColor("#f7d4a3"));
    } else {
        message = prefix + QStringLiteral(" → 缺页中断 → 找到空闲块 %1").arg(number(result.frame));
        highlightFrame(result.frame, QColor("#f7d4a3"));
    }
    phase_->setText(message);
    log_->appendPlainText(message);
    refreshControls();
    animationTimer_->start(speed_->value() / 2);
}

void VirtualPanel::finishStep() {
    const auto result = *pending_;
    pending_.reset();
    ++position_;
    const QString message = result.fault
        ? QStringLiteral("载入页 %1 到物理块 %2，更新页表与有效位。").arg(result.access.page).arg(number(result.frame))
        : QStringLiteral("页 %1 命中，更新时间与修改位。").arg(result.access.page);
    phase_->setText(message);
    log_->appendPlainText(message);
    render(result.frame);

    if (position_ == sequence_.size()) {
        autoRunning_ = false;
        phase_->setText(message + QStringLiteral(" 本轮访问结束。"));
    } else if (autoRunning_) {
        nextTimer_->start(speed_->value() / 2);
    }
    refreshControls();
}

void VirtualPanel::highlightFrame(std::size_t frame, const QColor& color) {
    for (int row = 0; row < frameTable_->rowCount(); ++row) {
        const QColor background = row == static_cast<int>(frame) ? color
            : (frameTable_->item(row, 1)->text() == QStringLiteral("空闲") ? QColor("#eef2f4") : QColor("#ffffff"));
        for (int column = 0; column < frameTable_->columnCount(); ++column) {
            frameTable_->item(row, column)->setBackground(background);
        }
    }
    frameTable_->scrollToItem(frameTable_->item(static_cast<int>(frame), 0));
}

void VirtualPanel::render(std::optional<std::size_t> highlighted) {
    const auto stats = pager_.statistics();
    metrics_->setText(QStringLiteral("%1    访问 %2    命中 %3    缺页 %4    缺页率 %5%    置换 %6    写回 %7\n"
                                    "页面大小 %8 B    物理内存容量 %9 B")
                          .arg(pager_.algorithm() == vm::Algorithm::FIFO ? "FIFO" : "LRU", number(stats.accesses),
                               number(stats.accesses - stats.faults), number(stats.faults),
                               QString::number(stats.faultRate() * 100.0, 'f', 2), number(stats.replacements),
                               number(stats.writeBacks), number(pager_.pageSize()),
                               number(pager_.frames().size() * static_cast<std::uint64_t>(pager_.pageSize()))));
    progressText_->setText(QStringLiteral("进度 %1 / %2").arg(number(position_), number(sequence_.size())));
    progress_->setRange(0, static_cast<int>(sequence_.size()));
    progress_->setValue(static_cast<int>(position_));

    const auto& frames = pager_.frames();
    frameTable_->setRowCount(static_cast<int>(frames.size()));
    for (std::size_t i = 0; i < frames.size(); ++i) {
        const auto& frame = frames[i];
        setRow(frameTable_, static_cast<int>(i), {number(i), frame.page ? QString::number(*frame.page) : QStringLiteral("空闲"),
            addressRange(i, pager_.pageSize()), frame.page ? number(frame.loadedAt) : QStringLiteral("—"),
            frame.page ? number(frame.lastUsedAt) : QStringLiteral("—")});
        if (!frame.page) {
            for (int column = 0; column < frameTable_->columnCount(); ++column) {
                frameTable_->item(static_cast<int>(i), column)->setBackground(QColor("#eef2f4"));
            }
        }
    }
    if (highlighted) {
        highlightFrame(*highlighted, QColor("#c6ead8"));
    }

    const auto& table = pager_.pageTable();
    pageTable_->setRowCount(static_cast<int>(table.size()));
    int row = 0;
    for (const auto& [page, entry] : table) {
        setRow(pageTable_, row, {QString::number(page), entry.frame ? number(*entry.frame) : QStringLiteral("—"),
                                entry.valid ? "1" : "0", entry.dirty ? "1" : "0", addressRange(page, pager_.pageSize())});
        pageTable_->item(row, 2)->setBackground(entry.valid ? QColor("#c6ead8") : QColor("#eef2f4"));
        if (entry.dirty) {
            pageTable_->item(row, 3)->setBackground(QColor("#f7d4a3"));
        }
        if (highlighted && entry.frame == highlighted) {
            pageTable_->scrollToItem(pageTable_->item(row, 0));
        }
        ++row;
    }
}

void VirtualPanel::refreshControls() {
    const bool active = autoRunning_ || pending_.has_value();
    const bool canStart = !active && !configurationChanged_ && position_ < sequence_.size();
    algorithm_->setEnabled(!active);
    frameCount_->setEnabled(!active);
    pageSize_->setEnabled(!active);
    input_->setEnabled(!active);
    load_->setEnabled(!active);
    demo_->setEnabled(!active);
    step_->setEnabled(canStart);
    run_->setEnabled(canStart);
    pause_->setEnabled(autoRunning_);
}
