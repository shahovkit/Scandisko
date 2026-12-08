#pragma once

#include <QString>
#include <QHash>
#include <QLocale>
#include <QMap>
#include <QStringList>

class Strings {
public:
    static Strings& instance();

    void setLanguage(const QString& lang);
    QString language() const { return m_lang; }
    // How numbers are written in the current language ("1,234" or "1 234").
    QLocale locale() const;

    // Translate key with optional parameter interpolation: {param}
    QString t(const QString& key, const QHash<QString, QString>& params = {}) const;

    // Languages with a translation table, and the keys one of them defines.
    QStringList languages() const { return m_translations.keys(); }
    QStringList keys(const QString& lang) const { return m_translations.value(lang).keys(); }

private:
    Strings();
    void initTranslations();

    QString m_lang = "en";
    // lang -> (key -> value)
    QMap<QString, QMap<QString, QString>> m_translations;
};
