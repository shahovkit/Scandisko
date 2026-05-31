#pragma once

#include <QString>
#include <QHash>
#include <QMap>

class Strings {
public:
    static Strings& instance();

    void setLanguage(const QString& lang);
    QString language() const { return m_lang; }

    // Translate key with optional parameter interpolation: {param}
    QString t(const QString& key, const QHash<QString, QString>& params = {}) const;

private:
    Strings();
    void initTranslations();

    QString m_lang = "en";
    // lang -> (key -> value)
    QMap<QString, QMap<QString, QString>> m_translations;
};
