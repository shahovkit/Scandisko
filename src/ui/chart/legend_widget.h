#pragma once

#include "core/file_types.h"
#include <QSize>
#include <QVector>
#include <QWidget>

// Color key under the chart: swatch + label per kind shown, wrapped and centered.
// It always takes the height every kind would need, so the chart above stays
// put whichever kinds a folder has.
class LegendWidget : public QWidget {
    Q_OBJECT
public:
    explicit LegendWidget(QWidget* parent = nullptr);
    void setKeys(const QVector<ColorKey>& keys);
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override { return reservedHeight(w); }
    QSize sizeHint() const override;
    // The legend's height at `width`.
    static int reservedHeight(int width);

protected:
    void paintEvent(QPaintEvent*) override;

private:
    static QVector<QVector<int>> rows(const QVector<ColorKey>& keys, int width);
    static double itemWidth(ColorKey key);

    QVector<ColorKey> m_keys;
};
