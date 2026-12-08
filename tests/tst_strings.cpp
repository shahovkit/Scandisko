#include "i18n/strings.h"
#include <QRegularExpression>
#include <QSet>
#include <QTest>

using namespace Qt::StringLiterals;

class TestStrings : public QObject {
    Q_OBJECT

private slots:
    void cleanup() { Strings::instance().setLanguage(QStringLiteral("en")); }

    void languages();
    void sameKeysInEveryLanguage();
    void noEmptyTranslations();
    void samePlaceholdersInEveryLanguage();
    void translate();
    void locale();
    void unknownKeyReturnsKey();
    void unknownLanguageFallsBackToEnglish();
};

static QSet<QString> keySet(const QString& lang) {
    const QStringList keys = Strings::instance().keys(lang);
    return QSet<QString>(keys.begin(), keys.end());
}

static QSet<QString> placeholders(const QString& text) {
    static const QRegularExpression rx(QStringLiteral("\\{(\\w+)\\}"));
    QSet<QString> names;
    for (const auto& m : rx.globalMatch(text)) names.insert(m.captured(1));
    return names;
}

void TestStrings::languages() {
    QCOMPARE(Strings::instance().languages(), (QStringList{u"en"_s, u"ru"_s}));
}

void TestStrings::sameKeysInEveryLanguage() {
    const QSet<QString> en = keySet(QStringLiteral("en"));
    QVERIFY(en.size() > 50);
    const QStringList languages = Strings::instance().languages();
    for (const QString& lang : languages) {
        const QSet<QString> other = keySet(lang);
        QVERIFY2(
            (en - other).isEmpty(),
            qPrintable(QString(lang + u" is missing: " + QStringList((en - other).values()).join(u", "))));
        QVERIFY2((other - en).isEmpty(),
                 qPrintable(QString(u"en is missing (from " + lang + u"): "
                                    + QStringList((other - en).values()).join(u", "))));
    }
}

void TestStrings::noEmptyTranslations() {
    Strings& s = Strings::instance();
    const QStringList languages = s.languages();
    for (const QString& lang : languages) {
        s.setLanguage(lang);
        const QStringList keys = s.keys(lang);
        for (const QString& key : keys)
            QVERIFY2(!s.t(key).isEmpty(), qPrintable(QString(lang + u": " + key)));
    }
}

void TestStrings::samePlaceholdersInEveryLanguage() {
    Strings& s = Strings::instance();
    const QStringList languages = s.languages();
    const QStringList keys = s.keys(QStringLiteral("en"));
    for (const QString& key : keys) {
        s.setLanguage(QStringLiteral("en"));
        const QSet<QString> en = placeholders(s.t(key));
        for (const QString& lang : languages) {
            s.setLanguage(lang);
            QVERIFY2(placeholders(s.t(key)) == en, qPrintable(QString(lang + u": " + key)));
        }
    }
}

void TestStrings::translate() {
    Strings& s = Strings::instance();
    QCOMPARE(s.t(QStringLiteral("toolbar.scan")), QStringLiteral("Scan"));
    QCOMPARE(s.t(QStringLiteral("drives.free_of"), {{"free", u"1 GB"_s}, {"total", u"2 GB"_s}}),
             QStringLiteral("1 GB free of 2 GB"));
    // The chart's label for a folder's small items (sunburst_widget.cpp).
    QCOMPARE(s.t(QStringLiteral("chart.small_items"), {{"count", u"2"_s}}), QStringLiteral("2 small items"));
    s.setLanguage(QStringLiteral("ru"));
    QCOMPARE(s.language(), QStringLiteral("ru"));
    QCOMPARE(s.t(QStringLiteral("toolbar.scan")), QString::fromUtf8("Сканировать"));
    QCOMPARE(s.t(QStringLiteral("drives.count"), {{"count", u"3"_s}}), QString::fromUtf8("Дисков: 3"));
    QCOMPARE(s.t(QStringLiteral("chart.small_items"), {{"count", u"2"_s}}),
             QString::fromUtf8("Мелкие элементы: 2"));
}

void TestStrings::locale() {
    Strings& s = Strings::instance();
    QCOMPARE(s.locale().toString(1234567), QStringLiteral("1,234,567"));
    s.setLanguage(QStringLiteral("ru"));
    QCOMPARE(s.locale().language(), QLocale::Russian);
    s.setLanguage(QStringLiteral("xx"));
    QCOMPARE(s.locale().language(), QLocale::English);
}

void TestStrings::unknownKeyReturnsKey() {
    QCOMPARE(Strings::instance().t(QStringLiteral("no.such.key")), QStringLiteral("no.such.key"));
}

void TestStrings::unknownLanguageFallsBackToEnglish() {
    Strings& s = Strings::instance();
    s.setLanguage(QStringLiteral("xx"));
    QCOMPARE(s.t(QStringLiteral("toolbar.scan")), QStringLiteral("Scan"));
}

QTEST_GUILESS_MAIN(TestStrings)
#include "tst_strings.moc"
