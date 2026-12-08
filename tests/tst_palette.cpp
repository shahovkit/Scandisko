#include "core/file_types.h"
#include "i18n/strings.h"
#include "ui/style/palette.h"
#include <QColor>
#include <QSet>
#include <QtTest>

class TestPalette : public QObject {
    Q_OBJECT

private slots:
    void init() { Strings::instance().setLanguage(QStringLiteral("en")); }
    void cleanupTestCase() { Strings::instance().setLanguage(QStringLiteral("en")); }

    void keyColor();
    void keyLabel();
};

void TestPalette::keyColor() {
    QCOMPARE(::keyColor(ColorKey::Folder), QColor(0x8B, 0x9B, 0xFF));
    QCOMPARE(::keyColor(ColorKey::Free), QColor(0x2A, 0x33, 0x44));
    // Every key has a color of its own; anything else gets Other's.
    QSet<QRgb> colors;
    for (int i = 0; i < static_cast<int>(ColorKey::Count); ++i)
        colors.insert(::keyColor(static_cast<ColorKey>(i)).rgb());
    QCOMPARE(colors.size(), static_cast<qsizetype>(ColorKey::Count));
    QCOMPARE(::keyColor(ColorKey::Count), ::keyColor(ColorKey::Other));
}

void TestPalette::keyLabel() {
    QCOMPARE(::keyLabel(ColorKey::Folder), QStringLiteral("Folders"));
    QCOMPARE(::keyLabel(ColorKey::Free), QStringLiteral("Free space"));
    QCOMPARE(::keyLabel(ColorKey::Count), QString());
    for (int i = 0; i < static_cast<int>(ColorKey::Count); ++i) {
        const QString label = ::keyLabel(static_cast<ColorKey>(i));
        QVERIFY2(!label.isEmpty() && !label.startsWith(QStringLiteral("legend.")), qPrintable(label));
    }
}

QTEST_GUILESS_MAIN(TestPalette)
#include "tst_palette.moc"
