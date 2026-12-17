#include "physical_panel.hpp"

#include <algorithm>
#include <QComboBox>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {

constexpr int maxCapacity = 1048576;

QString number(physical::Size value) {
    return QString::number(static_cast<qulonglong>(value));
}

QColor processColor(int pid) {
    const QColor colors[] = {QColor("#a9cbe6"), QColor("#b3d6c6"), QColor("#c6b8e3"),
                             QColor("#a6d7dc"), QColor("#dfbdd0"), QColor("#c6d6a8")};
    return colors[(pid - 1) % 6];
}

QString resultText(physical::Result result) {
    using physical::Result;
    switch (result) {
    case Result::Success: return QStringLiteral("操作成功");
    case Result::InvalidRequest: return QStringLiteral("PID 或申请大小无效");
    case Result::DuplicateProcess: return QStringLiteral("该 PID 已分配内存");
    case Result::NoSuitablePartition: return QStringLiteral("分区不足，没有足够大的连续空闲分区");
    case Result::ProcessNotFound: return QStringLiteral("未找到该进程");
    }
    return {};
}

} // namespace

class MemoryBar : public QWidget {
public:
    explicit MemoryBar(QWidget* parent = nullptr) : QWidget(parent) {
        setMinimumHeight(108);
    }

    void setMemory(std::vector<physical::Partition> partitions, physical::Size total) {
        partitions_ = std::move(partitions);
        total_ = total;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        if (total_ == 0) {
            return;
        }
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF area(4, 24, width() - 8, 50);
        const double scale = area.width() / static_cast<double>(total_);
        painter.setPen(QColor("#506478"));
        painter.drawText(QRectF(4, 0, width() - 8, 20), Qt::AlignLeft, QStringLiteral("低地址 0 KiB"));
        painter.drawText(QRectF(4, 0, width() - 8, 20), Qt::AlignRight,
                         QStringLiteral("高地址 %1 KiB").arg(number(total_)));

        for (const auto& part : partitions_) {
            const QRectF rect(area.left() + part.start * scale, area.top(), part.size * scale, area.height());
            const QColor color = part.isFree() ? QColor("#e0e8ed") : processColor(part.pid);
            painter.fillRect(rect, color);
            if (!part.isFree() && part.requested < part.size) {
                const QRectF fragment(rect.left() + part.requested * scale, rect.top(),
                                      (part.size - part.requested) * scale, rect.height());
                painter.fillRect(fragment, QColor("#f1c77d"));
            }
            painter.setPen(QPen(QColor("#ffffff"), 1));
            painter.drawRect(rect);
            if (rect.width() >= 45) {
                painter.setPen(QColor("#172a37"));
                const QString label = part.isFree() ? QStringLiteral("空闲") : QStringLiteral("P%1").arg(part.pid);
                painter.drawText(rect, Qt::AlignCenter, label + "\n" + number(part.size) + " KiB");
            }
        }

        const QColor colors[] = {QColor("#a9cbe6"), QColor("#e0e8ed"), QColor("#f1c77d")};
        const QString labels[] = {QStringLiteral("进程占用"), QStringLiteral("空闲分区"), QStringLiteral("内部碎片")};
        int x = 4;
        for (int i = 0; i < 3; ++i) {
            painter.fillRect(QRect(x, 88, 12, 12), colors[i]);
            painter.setPen(QColor("#506478"));
            painter.drawText(QRect(x + 18, 84, 90, 20), Qt::AlignVCenter, labels[i]);
            x += 112;
        }
    }

private:
    std::vector<physical::Partition> partitions_;
    physical::Size total_{};
};

PhysicalPanel::PhysicalPanel(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 16, 18, 16);
    layout->setSpacing(12);

    auto* configGroup = new QGroupBox(QStringLiteral("分区配置"));
    auto* configRow = new QHBoxLayout(configGroup);
    mode_ = new QComboBox;
    mode_->setObjectName("partitionMode");
    mode_->addItems({QStringLiteral("固定分区"), QStringLiteral("可变分区")});
    mode_->setCurrentIndex(1);
    configuration_ = new QStackedWidget;
    fixedSizes_ = new QLineEdit(QStringLiteral("128, 256, 128, 512"));
    fixedSizes_->setObjectName("fixedSizes");
    fixedSizes_->setPlaceholderText(QStringLiteral("各分区大小（KiB），用逗号分隔"));
    capacity_ = new QSpinBox;
    capacity_->setRange(1, maxCapacity);
    capacity_->setValue(1024);
    capacity_->setSuffix(QStringLiteral(" KiB"));
    configuration_->addWidget(fixedSizes_);
    configuration_->addWidget(capacity_);
    configuration_->setCurrentIndex(1);
    auto* apply = new QPushButton(QStringLiteral("应用配置 / 重置"));
    apply->setObjectName("applyPhysical");
    auto* demo = new QPushButton(QStringLiteral("碎片示例"));
    demo->setObjectName("fragmentationDemo");
    configRow->addWidget(new QLabel(QStringLiteral("分区模式")));
    configRow->addWidget(mode_);
    configRow->addWidget(new QLabel(QStringLiteral("分区大小 / 容量")));
    configRow->addWidget(configuration_, 1);
    configRow->addWidget(apply);
    configRow->addWidget(demo);
    layout->addWidget(configGroup);

    auto* operations = new QGroupBox(QStringLiteral("进程操作"));
    auto* operationRow = new QHBoxLayout(operations);
    strategy_ = new QComboBox;
    strategy_->addItems({QStringLiteral("首次适应 FF"), QStringLiteral("最佳适应 BF")});
    pid_ = new QSpinBox;
    pid_->setObjectName("processId");
    pid_->setRange(1, 999999);
    request_ = new QSpinBox;
    request_->setObjectName("requestSize");
    request_->setRange(1, maxCapacity);
    request_->setValue(128);
    request_->setSuffix(QStringLiteral(" KiB"));
    auto* allocateButton = new QPushButton(QStringLiteral("分配内存"));
    allocateButton->setObjectName("allocateProcess");
    allocateButton->setProperty("primary", true);
    auto* releaseButton = new QPushButton(QStringLiteral("回收内存"));
    releaseButton->setObjectName("releaseProcess");
    operationRow->addWidget(new QLabel(QStringLiteral("算法")));
    operationRow->addWidget(strategy_);
    operationRow->addSpacing(12);
    operationRow->addWidget(new QLabel(QStringLiteral("PID")));
    operationRow->addWidget(pid_);
    operationRow->addWidget(new QLabel(QStringLiteral("申请大小")));
    operationRow->addWidget(request_);
    operationRow->addStretch();
    operationRow->addWidget(allocateButton);
    operationRow->addWidget(releaseButton);
    layout->addWidget(operations);

    auto* overview = new QGroupBox(QStringLiteral("物理内存布局"));
    auto* overviewLayout = new QVBoxLayout(overview);
    status_ = new QLabel;
    stats_ = new QLabel;
    stats_->setObjectName("metrics");
    stats_->setWordWrap(true);
    bar_ = new MemoryBar;
    overviewLayout->addWidget(status_);
    overviewLayout->addWidget(stats_);
    overviewLayout->addWidget(bar_);
    layout->addWidget(overview);

    auto* details = new QHBoxLayout;
    auto* tableGroup = new QGroupBox(QStringLiteral("分区明细"));
    auto* tableLayout = new QVBoxLayout(tableGroup);
    table_ = new QTableWidget(0, 5);
    table_->setObjectName("partitionTable");
    table_->setHorizontalHeaderLabels({QStringLiteral("起始地址"), QStringLiteral("大小 (KiB)"),
                                      QStringLiteral("PID / 状态"), QStringLiteral("实际申请"), QStringLiteral("内部碎片")});
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table_->verticalHeader()->hide();
    table_->verticalHeader()->setDefaultSectionSize(28);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableLayout->addWidget(table_);
    auto* logGroup = new QGroupBox(QStringLiteral("操作记录"));
    auto* logLayout = new QVBoxLayout(logGroup);
    log_ = new QPlainTextEdit;
    log_->setObjectName("physicalLog");
    log_->setReadOnly(true);
    log_->setMaximumBlockCount(500);
    logLayout->addWidget(log_);
    details->addWidget(tableGroup, 3);
    details->addWidget(logGroup, 2);
    layout->addLayout(details, 1);

    connect(mode_, qOverload<int>(&QComboBox::currentIndexChanged), configuration_, &QStackedWidget::setCurrentIndex);
    connect(apply, &QPushButton::clicked, this, &PhysicalPanel::applyConfiguration);
    connect(demo, &QPushButton::clicked, this, &PhysicalPanel::loadDemo);
    connect(allocateButton, &QPushButton::clicked, this, &PhysicalPanel::allocate);
    connect(releaseButton, &QPushButton::clicked, this, &PhysicalPanel::release);
    connect(table_, &QTableWidget::cellClicked, this, [this](int row, int) {
        const auto parts = memory_.snapshot();
        if (row >= 0 && static_cast<std::size_t>(row) < parts.size() && !parts[row].isFree()) {
            pid_->setValue(parts[row].pid);
        }
    });
    refresh();
    log(QStringLiteral("初始化：1024 KiB 可变分区。"));
}

void PhysicalPanel::applyConfiguration() {
    if (mode_->currentIndex() == 0) {
        const auto tokens = fixedSizes_->text().trimmed().split(QRegularExpression(QStringLiteral("[,，\\s]+")), Qt::SkipEmptyParts);
        std::vector<physical::Size> sizes;
        physical::Size total = 0;
        for (const auto& token : tokens) {
            bool valid = false;
            const auto size = token.toULongLong(&valid);
            if (!valid || size == 0 || size > maxCapacity - total || sizes.size() >= 256) {
                log(QStringLiteral("配置无效：输入 1–256 个正整数，合计不超过 1048576 KiB。"));
                return;
            }
            total += size;
            sizes.push_back(size);
        }
        if (sizes.empty()) {
            log(QStringLiteral("请输入至少一个固定分区大小。"));
            return;
        }
        memory_.configureFixed(sizes);
    } else {
        memory_.configureVariable(static_cast<physical::Size>(capacity_->value()));
    }
    log_->clear();
    log(QStringLiteral("已重新配置内存，所有进程和分区状态已重置。"));
    refresh();
}

void PhysicalPanel::allocate() {
    const auto fit = strategy_->currentIndex() == 0 ? physical::Fit::First : physical::Fit::Best;
    const auto result = memory_.allocate(pid_->value(), request_->value(), fit);
    log(QStringLiteral("P%1 申请 %2 KiB：%3").arg(pid_->value()).arg(request_->value()).arg(resultText(result)));
    refresh();
    if (result == physical::Result::Success && pid_->value() < pid_->maximum()) {
        pid_->stepUp();
    }
}

void PhysicalPanel::release() {
    const auto result = memory_.release(pid_->value());
    log(QStringLiteral("回收 P%1：%2").arg(pid_->value()).arg(resultText(result)));
    refresh();
}

void PhysicalPanel::loadDemo() {
    mode_->setCurrentIndex(1);
    capacity_->setValue(100);
    strategy_->setCurrentIndex(0);
    memory_.configureVariable(100);
    for (int process = 1; process <= 4; ++process) {
        memory_.allocate(process, 20);
    }
    memory_.release(1);
    memory_.release(3);
    pid_->setValue(5);
    request_->setValue(30);
    log_->clear();
    log(QStringLiteral("100 KiB 内存：P1–P4 各占 20 KiB，随后释放 P1、P3。"));
    log(QStringLiteral("三个 20 KiB 空闲块共 60 KiB。P5 申请 30 KiB 将失败。"));
    log(QStringLiteral("回收 P2 后前两个空闲块连接为 60 KiB，再申请 P5 应成功。"));
    refresh();
}

void PhysicalPanel::refresh() {
    const bool fixed = memory_.mode() == physical::Mode::Fixed;
    strategy_->setEnabled(!fixed);
    status_->setText(fixed ? QStringLiteral("当前模式  固定分区 · 按地址顺序匹配") : QStringLiteral("当前模式  可变分区 · 空闲分区链"));
    const auto stats = memory_.statistics();
    stats_->setText(QStringLiteral("总容量 %1 KiB    已占用 %2 KiB    空闲 %3 KiB    最大空闲块 %4 KiB\n"
                                  "实际申请 %5 KiB    内部碎片 %6 KiB    外部碎片 %7")
                        .arg(number(stats.capacity), number(stats.occupied), number(stats.free), number(stats.largestFree),
                             number(stats.requested), number(stats.internalFragmentation),
                             fixed ? QStringLiteral("—") : number(stats.externalFragmentation) + " KiB"));
    const auto parts = memory_.snapshot();
    bar_->setMemory(parts, stats.capacity);
    table_->setRowCount(static_cast<int>(parts.size()));
    for (std::size_t row = 0; row < parts.size(); ++row) {
        const auto& part = parts[row];
        const QString cells[] = {number(part.start), number(part.size),
                                 part.isFree() ? QStringLiteral("空闲") : QStringLiteral("P%1").arg(part.pid),
                                 part.isFree() ? QStringLiteral("—") : number(part.requested),
                                 part.isFree() ? QStringLiteral("—") : number(part.size - part.requested)};
        for (int col = 0; col < 5; ++col) {
            auto* item = new QTableWidgetItem(cells[col]);
            item->setTextAlignment(Qt::AlignCenter);
            item->setToolTip(cells[col]);
            if (col == 2) {
                item->setBackground(part.isFree() ? QColor("#e0e8ed") : processColor(part.pid));
            }
            table_->setItem(static_cast<int>(row), col, item);
        }
    }
}

void PhysicalPanel::log(const QString& message) {
    log_->appendPlainText(message);
}
