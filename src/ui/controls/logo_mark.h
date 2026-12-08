#pragma once

#include <QSize>
#include <QWidget>

// The app mark plus "Scandisko" word, as in every toolbar.
class LogoMark : public QWidget {
    Q_OBJECT
public:
    explicit LogoMark(bool withName, QWidget* parent = nullptr);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent*) override;

private:
    bool m_withName;
};
