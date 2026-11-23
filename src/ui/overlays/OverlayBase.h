#pragma once

#include <QWidget>

namespace nonetgrid {

class MonumentCard;

class OverlayBase : public QWidget
{
    Q_OBJECT

public:
    explicit OverlayBase(QWidget *parent = nullptr);

signals:
    void closed();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

    MonumentCard *card() const;

private:
    MonumentCard *m_card = nullptr;
};

}  // namespace nonetgrid
