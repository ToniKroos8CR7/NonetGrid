#include "gamepage.h"

#include "boardwidget.h"

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

namespace {
QPushButton *roundButton(const QString &text, const QString &color, int size = 58)
{
    auto *button = new QPushButton(text);
    button->setFixedSize(size, size);
    button->setCursor(Qt::PointingHandCursor);
    button->setStyleSheet(QStringLiteral(
        "QPushButton { background: %1; color: white; border: 3px solid rgba(255,255,255,0.45);"
        "border-radius: %2px; font-size: %3px; font-weight: 700; }"
        "QPushButton:hover { background: %4; }"
        "QPushButton:disabled { color: rgba(255,255,255,0.35); background: rgba(255,255,255,0.12);"
        "border-color: rgba(255,255,255,0.12); }")
                              .arg(color).arg(size / 2).arg(size * 0.48).arg(color));
    return button;
}
}

GamePage::GamePage(QWidget *parent)
    : QWidget(parent)
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(20, 18, 20, 22);
    mainLayout->setSpacing(5);

    auto *statusLayout = new QHBoxLayout;
    auto *stars = new QLabel(QStringLiteral("★  6630  ✚"));
    auto *gems = new QLabel(QStringLiteral("◆  3  ✚"));
    const QString statusStyle = QStringLiteral(
        "QLabel { background: #bd6837; color: white; border: 3px solid #edb25f;"
        "border-radius: 17px; padding: 4px 10px; font-size: 17px; font-weight: 800; }");
    stars->setStyleSheet(statusStyle);
    gems->setStyleSheet(statusStyle);
    auto *gearButton = roundButton(QStringLiteral("⚙"), QStringLiteral("#b7d8ee"), 52);
    gearButton->setStyleSheet(gearButton->styleSheet() + QStringLiteral("QPushButton { color: #edf8ff; }"));
    statusLayout->addWidget(stars);
    statusLayout->addSpacing(8);
    statusLayout->addWidget(gems);
    statusLayout->addStretch();
    statusLayout->addWidget(gearButton);
    mainLayout->addLayout(statusLayout);

    m_timeLabel = new QLabel(QStringLiteral("00:00"));
    m_timeLabel->setAlignment(Qt::AlignCenter);
    m_timeLabel->setStyleSheet(QStringLiteral("color: white; font-size: 15px; font-weight: 700;"));
    mainLayout->addWidget(m_timeLabel);

    m_titleLabel = new QLabel;
    m_titleLabel->setAlignment(Qt::AlignCenter);
    m_titleLabel->setStyleSheet(QStringLiteral("color: #f5f6ff; font-size: 16px; font-weight: 700;"));
    mainLayout->addWidget(m_titleLabel);

    auto *historyLayout = new QHBoxLayout;
    historyLayout->addStretch();
    m_undoButton = roundButton(QStringLiteral("↶"), QStringLiteral("rgba(225,238,255,0.30)"), 48);
    m_redoButton = roundButton(QStringLiteral("↷"), QStringLiteral("rgba(225,238,255,0.30)"), 48);
    auto *resetButton = roundButton(QStringLiteral("↻"), QStringLiteral("#b9ddf2"), 54);
    historyLayout->addWidget(m_undoButton);
    historyLayout->addWidget(m_redoButton);
    historyLayout->addWidget(resetButton);
    mainLayout->addLayout(historyLayout);

    m_board = new BoardWidget;
    mainLayout->addWidget(m_board, 1);

    auto *controlsLayout = new QHBoxLayout;
    controlsLayout->setSpacing(14);
    auto *backButton = roundButton(QStringLiteral("‹"), QStringLiteral("#eaa347"), 72);
    auto *fillCrossGroup = new QButtonGroup(this);
    fillCrossGroup->setExclusive(true);
    m_fillButton = roundButton(QStringLiteral("■"), QStringLiteral("#f1b558"), 68);
    m_crossButton = roundButton(QStringLiteral("×"), QStringLiteral("#f1b558"), 68);
    m_fillButton->setCheckable(true);
    m_crossButton->setCheckable(true);
    m_fillButton->setChecked(true);
    fillCrossGroup->addButton(m_fillButton);
    fillCrossGroup->addButton(m_crossButton);
    const QString selectedStyle = QStringLiteral(
        "QPushButton:checked { background: #fff2ae; color: #075f47; border: 4px solid #fff8d5; }");
    m_fillButton->setStyleSheet(m_fillButton->styleSheet() + selectedStyle);
    m_crossButton->setStyleSheet(m_crossButton->styleSheet() + selectedStyle);
    auto *hintButton = roundButton(QStringLiteral("💡"), QStringLiteral("#7fc840"), 72);
    hintButton->setToolTip(QStringLiteral("提示：填写一个正确格子"));
    controlsLayout->addWidget(backButton);
    controlsLayout->addStretch();
    controlsLayout->addWidget(m_fillButton);
    controlsLayout->addWidget(m_crossButton);
    controlsLayout->addStretch();
    controlsLayout->addWidget(hintButton);
    mainLayout->addLayout(controlsLayout);

    m_successOverlay = new QWidget(this);
    m_successOverlay->setStyleSheet(QStringLiteral("background: rgba(19,52,91,185);"));
    auto *successLayout = new QVBoxLayout(m_successOverlay);
    successLayout->addStretch();
    auto *perfect = new QLabel(QStringLiteral("Perfect 👍"));
    perfect->setAlignment(Qt::AlignCenter);
    perfect->setStyleSheet(QStringLiteral(
        "background: transparent; color: #fff7b2; font-family: 'Segoe UI Emoji';"
        "font-size: 42px; font-weight: 900;"));
    successLayout->addWidget(perfect);
    auto *againButton = new QPushButton(QStringLiteral("再玩一次"));
    auto *chooseButton = new QPushButton(QStringLiteral("返回选题"));
    const QString successButtonStyle = QStringLiteral(
        "QPushButton { background: #77bb35; color: white; border: 2px solid #dff5b5;"
        "border-radius: 18px; padding: 10px 28px; font-size: 18px; font-weight: 700; }"
        "QPushButton:hover { background: #8dcc46; }");
    againButton->setStyleSheet(successButtonStyle);
    chooseButton->setStyleSheet(successButtonStyle);
    successLayout->addSpacing(18);
    successLayout->addWidget(againButton, 0, Qt::AlignCenter);
    successLayout->addWidget(chooseButton, 0, Qt::AlignCenter);
    successLayout->addStretch();
    m_successOverlay->hide();

    m_timer = new QTimer(this);
    m_timer->setInterval(1000);
    connect(m_timer, &QTimer::timeout, this, [this] {
        ++m_seconds;
        m_timeLabel->setText(QStringLiteral("%1:%2")
                                 .arg(m_seconds / 60, 2, 10, QLatin1Char('0'))
                                 .arg(m_seconds % 60, 2, 10, QLatin1Char('0')));
    });
    connect(backButton, &QPushButton::clicked, this, &GamePage::backRequested);
    connect(chooseButton, &QPushButton::clicked, this, &GamePage::backRequested);
    connect(resetButton, &QPushButton::clicked, m_board, &BoardWidget::reset);
    connect(againButton, &QPushButton::clicked, m_board, &BoardWidget::reset);
    connect(m_undoButton, &QPushButton::clicked, m_board, &BoardWidget::undo);
    connect(m_redoButton, &QPushButton::clicked, m_board, &BoardWidget::redo);
    connect(hintButton, &QPushButton::clicked, m_board, &BoardWidget::hint);
    connect(m_fillButton, &QPushButton::clicked, this, [this] { m_board->setCrossMode(false); });
    connect(m_crossButton, &QPushButton::clicked, this, [this] { m_board->setCrossMode(true); });
    connect(m_board, &BoardWidget::changed, this, [this] {
        m_undoButton->setEnabled(m_board->canUndo());
        m_redoButton->setEnabled(m_board->canRedo());
        m_successOverlay->hide();
        if (!m_timer->isActive())
            m_timer->start();
    });
    connect(m_board, &BoardWidget::solved, this, [this] {
        m_timer->stop();
        m_successOverlay->raise();
        m_successOverlay->show();
    });
    m_undoButton->setEnabled(false);
    m_redoButton->setEnabled(false);
}

void GamePage::setPuzzle(const Puzzle &puzzle)
{
    m_successOverlay->hide();
    m_seconds = 0;
    m_timeLabel->setText(QStringLiteral("00:00"));
    m_titleLabel->setText(QStringLiteral("%1 · %2 · %3 × %3")
                              .arg(PuzzleLibrary::difficultyName(puzzle.difficulty), puzzle.title)
                              .arg(puzzle.size));
    m_fillButton->setChecked(true);
    m_board->setCrossMode(false);
    m_board->setPuzzle(puzzle);
    m_timer->start();
}

void GamePage::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    QLinearGradient gradient(0, 0, 0, height());
    gradient.setColorAt(0, QColor(102, 111, 184));
    gradient.setColorAt(0.52, QColor(126, 166, 235));
    gradient.setColorAt(1, QColor(116, 148, 218));
    painter.fillRect(rect(), gradient);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(172, 205, 255, 24));
    painter.drawEllipse(QRectF(-width() * 0.25, height() * 0.15, width() * 1.2, height() * 0.55));
}

void GamePage::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    m_successOverlay->setGeometry(rect());
}
