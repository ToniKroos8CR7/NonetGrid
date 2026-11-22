#pragma once

#include <QPixmap>
#include <QWidget>

class ReferencePage : public QWidget
{
    Q_OBJECT

public:
    enum Mode { Cover, Difficulty, Level };

    ReferencePage(Mode mode, const QString &imagePath, QWidget *parent = nullptr);
    void setAvailableLevels(const QVector<bool> &available);

signals:
    void backRequested();
    void startRequested();
    void difficultySelected(int difficulty);
    void levelSelected(int level);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;

private:
    QRectF imageRect() const;
    QPointF normalizedPosition(const QPointF &position) const;
    int levelAt(const QPointF &position) const;
    bool isInteractive(const QPointF &position) const;

    Mode m_mode;
    int m_difficulty = 0;
    QPixmap m_image;
    QVector<bool> m_available;
};
