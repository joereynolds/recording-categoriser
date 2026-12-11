#pragma once

#include <QWidget>

class StarRating : public QWidget {
    Q_OBJECT
public:
    explicit StarRating(QWidget *parent = nullptr);
    int rating() const { return m_rating; }
    void setRating(int rating);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }

signals:
    void ratingChanged(int rating);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void leaveEvent(QEvent *) override;

private:
    int starSize() const;
    int starAt(const QPoint &p) const;
    int m_rating = 0;
    int m_hover = 0;
};
