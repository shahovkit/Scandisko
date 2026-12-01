#include "strings.h"

Strings& Strings::instance() {
    static Strings s;
    return s;
}

Strings::Strings() {
    initTranslations();
}

void Strings::setLanguage(const QString& lang) {
    m_lang = lang;
}

QString Strings::t(const QString& key, const QHash<QString, QString>& params) const {
    const auto& map = m_translations.value(m_lang, m_translations["en"]);
    QString result = map.value(key, key);
    for (auto it = params.cbegin(); it != params.cend(); ++it) {
        result.replace("{" + it.key() + "}", it.value());
    }
    return result;
}

void Strings::initTranslations() {
    // English
    QMap<QString, QString> en;
    en["toolbar.choose_path"] = "Choose Path";
    en["toolbar.scan"] = "Scan";
    en["toolbar.cancel"] = "Cancel";
    en["toolbar.refresh"] = "Refresh";
    en["toolbar.sunburst"] = "Sunburst";
    en["toolbar.treemap"] = "Treemap";
    en["toolbar.flamegraph"] = "Flamegraph";
    en["toolbar.settings"] = "Settings";
    en["drives.select"] = "Select a drive to scan";
    en["drives.free_of"] = "{free} free of {total}";
    en["progress.scanning_items"] = "Scanning items";
    en["progress.accounted"] = "{accounted} of ~{total}";
    en["progress.estimate_warning"] = "Estimate may change as new folders are discovered";
    en["progress.elapsed"] = "Elapsed: {time}";
    en["progress.building_chart"] = "Building chart...";
    en["progress.finalizing"] = "Finalizing...";
    en["actions.show_in_explorer"] = "Show in Explorer";
    en["actions.delete"] = "Delete";
    en["actions.copy_path"] = "Copy Path";
    en["actions.cancel"] = "Cancel";
    en["actions.close"] = "Close";
    en["delete.confirm_title"] = "Confirm Deletion";
    en["delete.confirm_file"] = "Permanently delete the file \"{name}\" ({size})?";
    en["delete.confirm_folder"] = "Permanently delete the folder \"{name}\" and all its contents ({size})?";
    en["delete.cannot_undo"] = "This action cannot be undone.";
    en["delete.error_title"] = "Delete Failed";
    en["errors.scan_failed"] = "Scan failed: {message}";
    en["errors.delete_failed"] = "Could not delete: {message}";
    en["errors.delete_in_use"] = "The file or folder could not be deleted. It may be in use by another program.";
    en["errors.no_directory"] = "No directory selected";
    en["tooltip.size"] = "Size";
    en["tooltip.size_on_disk"] = "{size} ({on_disk} on disk)";
    en["tooltip.run_as_admin"] = "Run as administrator to scan these files";
    en["chart.back"] = "Back";
    en["chart.reset"] = "Reset";
    en["settings.title"] = "Settings";
    en["settings.language"] = "Language";

    // Russian
    QMap<QString, QString> ru;
    ru["toolbar.choose_path"] = QString::fromUtf8("Выбрать путь");
    ru["toolbar.scan"] = QString::fromUtf8("Сканировать");
    ru["toolbar.cancel"] = QString::fromUtf8("Отмена");
    ru["toolbar.refresh"] = QString::fromUtf8("Обновить");
    ru["toolbar.sunburst"] = "Sunburst";
    ru["toolbar.treemap"] = "Treemap";
    ru["toolbar.flamegraph"] = "Flamegraph";
    ru["toolbar.settings"] = QString::fromUtf8("Настройки");
    ru["drives.select"] = QString::fromUtf8("Выберите диск для сканирования");
    ru["drives.free_of"] = QString::fromUtf8("{free} свободно из {total}");
    ru["progress.scanning_items"] = QString::fromUtf8("Сканирование элементов");
    ru["progress.accounted"] = QString::fromUtf8("{accounted} из ~{total}");
    ru["progress.estimate_warning"] = QString::fromUtf8("Оценка может измениться по мере обнаружения новых папок");
    ru["progress.elapsed"] = QString::fromUtf8("Прошло: {time}");
    ru["progress.building_chart"] = QString::fromUtf8("Построение диаграммы...");
    ru["progress.finalizing"] = QString::fromUtf8("Завершение...");
    ru["actions.show_in_explorer"] = QString::fromUtf8("Показать в проводнике");
    ru["actions.delete"] = QString::fromUtf8("Удалить");
    ru["actions.copy_path"] = QString::fromUtf8("Копировать путь");
    ru["actions.cancel"] = QString::fromUtf8("Отмена");
    ru["actions.close"] = QString::fromUtf8("Закрыть");
    ru["delete.confirm_title"] = QString::fromUtf8("Подтверждение удаления");
    ru["delete.confirm_file"] = QString::fromUtf8("Удалить файл «{name}» ({size}) безвозвратно?");
    ru["delete.confirm_folder"] = QString::fromUtf8("Удалить папку «{name}» со всем содержимым ({size}) безвозвратно?");
    ru["delete.cannot_undo"] = QString::fromUtf8("Это действие нельзя отменить.");
    ru["delete.error_title"] = QString::fromUtf8("Ошибка удаления");
    ru["errors.scan_failed"] = QString::fromUtf8("Ошибка сканирования: {message}");
    ru["errors.delete_failed"] = QString::fromUtf8("Не удалось удалить: {message}");
    ru["errors.delete_in_use"] = QString::fromUtf8("Не удалось удалить файл или папку. Возможно, он используется другой программой.");
    ru["errors.no_directory"] = QString::fromUtf8("Каталог не выбран");
    ru["tooltip.size"] = QString::fromUtf8("Размер");
    ru["tooltip.size_on_disk"] = QString::fromUtf8("{size} ({on_disk} на диске)");
    ru["tooltip.run_as_admin"] = QString::fromUtf8("Для сканирования этих файлов запустите от имени администратора");
    ru["chart.back"] = QString::fromUtf8("Назад");
    ru["chart.reset"] = QString::fromUtf8("Сброс");
    ru["settings.title"] = QString::fromUtf8("Настройки");
    ru["settings.language"] = QString::fromUtf8("Язык");

    m_translations["en"] = en;
    m_translations["ru"] = ru;
}
