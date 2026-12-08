#pragma once

#include <QAnyStringView>
#include <QLocale>
#include <QMap>
#include <QString>
#include <QStringList>
#include <initializer_list>

class Strings {
public:
    static Strings& instance();

    void setLanguage(const QString& lang);
    QString language() const { return m_lang; }
    // How numbers are written in the current language ("1,234" or "1 234").
    QLocale locale() const;

    // A value for a {name} placeholder: t("drives.count", {{"count", n}}).
    struct Arg {
        QAnyStringView name;
        QString value;
    };

    // Translate key with optional parameter interpolation: {param}
    QString t(QAnyStringView key, std::initializer_list<Arg> params = {}) const;

    // Languages with a translation table, and the keys one of them defines.
    // The tests check every table through these; the app knows its two.
    // cppcheck-suppress unusedFunction
    QStringList languages() const { return m_translations.keys(); }
    QStringList keys(const QString& lang) const { return m_translations.value(lang).keys(); }

private:
    Strings();
    void initTranslations();

    QString m_lang = QStringLiteral("en");
    // lang -> (key -> value)
    QMap<QString, QMap<QString, QString>> m_translations;
};
