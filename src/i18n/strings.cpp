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
    en["toolbar.switch_to_light"] = "Switch to light theme";
    en["toolbar.switch_to_dark"] = "Switch to dark theme";
    en["drives.select"] = "Select a drive to scan";
    en["drives.free_of"] = "{free} free of {total}";
    en["progress.scanning_items"] = "Scanning items";
    en["progress.accounted"] = "{accounted} of ~{total}";
    en["progress.estimate_warning"] = "Estimate may change as new folders are discovered";
    en["progress.elapsed"] = "Elapsed: {time}";
    en["progress.building_chart"] = "Building chart...";
    en["progress.finalizing"] = "Finalizing...";
    en["details.name"] = "Name";
    en["details.path"] = "Path";
    en["details.size"] = "Size";
    en["details.percent_of_parent"] = "% of parent";
    en["details.type"] = "Type";
    en["details.created"] = "Created";
    en["details.items"] = "Items";
    en["details.directory"] = "Directory";
    en["details.file"] = "File";
    en["details.free_space"] = "Free space";
    en["details.inaccessible"] = "Inaccessible";
    en["details.inaccessible_dirs"] = "Inaccessible directories ({count}):";
    en["details.no_selection"] = "Click a chart element to see details";
    en["actions.open"] = "Open";
    en["actions.show_in_explorer"] = "Show in Explorer";
    en["actions.delete"] = "Delete";
    en["actions.copy_path"] = "Copy Path";
    en["actions.rescan_folder"] = "Rescan This Folder";
    en["errors.scan_failed"] = "Scan failed: {message}";
    en["errors.delete_failed"] = "Could not delete: {message}";
    en["errors.delete_in_use"] = "The file or folder could not be deleted. It may be in use by another program.";
    en["errors.no_directory"] = "No directory selected";
    en["tooltip.size"] = "Size";
    en["tooltip.run_as_admin"] = "Run as administrator to scan these files";
    en["chart.back"] = "Back";
    en["chart.reset"] = "Reset";
    en["settings.title"] = "Settings";
    en["settings.chart_coloring"] = "Chart coloring";
    en["settings.color_by_file_type"] = "Color by file type";
    en["settings.color_by_size"] = "Color by size";
    en["settings.color_random"] = "Random colors";
    en["settings.color_by_ownership"] = "System vs User (by install date)";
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
    ru["toolbar.switch_to_light"] = QString::fromUtf8("Переключить на светлую тему");
    ru["toolbar.switch_to_dark"] = QString::fromUtf8("Переключить на тёмную тему");
    ru["drives.select"] = QString::fromUtf8("Выберите диск для сканирования");
    ru["drives.free_of"] = QString::fromUtf8("{free} свободно из {total}");
    ru["progress.scanning_items"] = QString::fromUtf8("Сканирование элементов");
    ru["progress.accounted"] = QString::fromUtf8("{accounted} из ~{total}");
    ru["progress.estimate_warning"] = QString::fromUtf8("Оценка может измениться по мере обнаружения новых папок");
    ru["progress.elapsed"] = QString::fromUtf8("Прошло: {time}");
    ru["progress.building_chart"] = QString::fromUtf8("Построение диаграммы...");
    ru["progress.finalizing"] = QString::fromUtf8("Завершение...");
    ru["details.name"] = QString::fromUtf8("Имя");
    ru["details.path"] = QString::fromUtf8("Путь");
    ru["details.size"] = QString::fromUtf8("Размер");
    ru["details.percent_of_parent"] = QString::fromUtf8("% от родителя");
    ru["details.type"] = QString::fromUtf8("Тип");
    ru["details.created"] = QString::fromUtf8("Создан");
    ru["details.items"] = QString::fromUtf8("Элементы");
    ru["details.directory"] = QString::fromUtf8("Папка");
    ru["details.file"] = QString::fromUtf8("Файл");
    ru["details.free_space"] = QString::fromUtf8("Свободное место");
    ru["details.inaccessible"] = QString::fromUtf8("Недоступно");
    ru["details.inaccessible_dirs"] = QString::fromUtf8("Недоступные папки ({count}):");
    ru["details.no_selection"] = QString::fromUtf8("Нажмите на элемент диаграммы для просмотра деталей");
    ru["actions.open"] = QString::fromUtf8("Открыть");
    ru["actions.show_in_explorer"] = QString::fromUtf8("Показать в проводнике");
    ru["actions.delete"] = QString::fromUtf8("Удалить");
    ru["actions.copy_path"] = QString::fromUtf8("Копировать путь");
    ru["actions.rescan_folder"] = QString::fromUtf8("Пересканировать папку");
    ru["errors.scan_failed"] = QString::fromUtf8("Ошибка сканирования: {message}");
    ru["errors.delete_failed"] = QString::fromUtf8("Не удалось удалить: {message}");
    ru["errors.delete_in_use"] = QString::fromUtf8("Не удалось удалить файл или папку. Возможно, он используется другой программой.");
    ru["errors.no_directory"] = QString::fromUtf8("Каталог не выбран");
    ru["tooltip.size"] = QString::fromUtf8("Размер");
    ru["tooltip.run_as_admin"] = QString::fromUtf8("Для сканирования этих файлов запустите от имени администратора");
    ru["chart.back"] = QString::fromUtf8("Назад");
    ru["chart.reset"] = QString::fromUtf8("Сброс");
    ru["settings.title"] = QString::fromUtf8("Настройки");
    ru["settings.chart_coloring"] = QString::fromUtf8("Цвет диаграммы");
    ru["settings.color_by_file_type"] = QString::fromUtf8("По типу файла");
    ru["settings.color_by_size"] = QString::fromUtf8("По размеру");
    ru["settings.color_random"] = QString::fromUtf8("Случайные цвета");
    ru["settings.color_by_ownership"] = QString::fromUtf8("Системные vs Пользователь (по дате установки)");
    ru["settings.language"] = QString::fromUtf8("Язык");

    m_translations["en"] = en;
    m_translations["ru"] = ru;
}
