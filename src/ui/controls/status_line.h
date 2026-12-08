#pragma once

#include <QColor>
#include <QSize>
#include <QString>
#include <QWidget>

// Status bar line: color chip, bright name, muted details; elided to fit.
class StatusLine : public QWidget {
    Q_OBJECT
public:
    explicit StatusLine(QWidget* parent = nullptr);
    void set(const QColor& chip, const QString& name, const QString& info);
    QSize minimumSizeHint() const override { return {40, 20}; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QColor m_chip;
    QString m_name, m_info;
};
