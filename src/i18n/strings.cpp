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

QLocale Strings::locale() const {
    return m_lang == QLatin1String("ru") ? QLocale(QLocale::Russian) : QLocale(QLocale::English);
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
    QMap<QString, QString> en;
    QMap<QString, QString> ru;
    en["toolbar.scan"] = QString::fromUtf8("Scan");
    ru["toolbar.scan"] = QString::fromUtf8("Сканировать");
    en["toolbar.cancel"] = QString::fromUtf8("Cancel");
    ru["toolbar.cancel"] = QString::fromUtf8("Отмена");
    en["toolbar.settings"] = QString::fromUtf8("Settings");
    ru["toolbar.settings"] = QString::fromUtf8("Настройки");
    en["window.minimize"] = QString::fromUtf8("Minimize");
    ru["window.minimize"] = QString::fromUtf8("Свернуть");
    en["window.maximize"] = QString::fromUtf8("Maximize");
    ru["window.maximize"] = QString::fromUtf8("Развернуть");
    en["window.restore"] = QString::fromUtf8("Restore Down");
    ru["window.restore"] = QString::fromUtf8("Свернуть в окно");
    en["window.close"] = QString::fromUtf8("Close");
    ru["window.close"] = QString::fromUtf8("Закрыть");
    en["drives.eyebrow"] = QString::fromUtf8("New scan");
    ru["drives.eyebrow"] = QString::fromUtf8("Новое сканирование");
    en["drives.select"] = QString::fromUtf8("Select drives to scan");
    ru["drives.select"] = QString::fromUtf8("Выберите диски для сканирования");
    en["drives.free_of"] = QString::fromUtf8("{free} free of {total}");
    ru["drives.free_of"] = QString::fromUtf8("{free} свободно из {total}");
    en["drives.local_disk"] = QString::fromUtf8("Local Disk");
    ru["drives.local_disk"] = QString::fromUtf8("Локальный диск");
    en["drives.kind.system"] = QString::fromUtf8("System");
    ru["drives.kind.system"] = QString::fromUtf8("Системный");
    en["drives.kind.local"] = QString::fromUtf8("Internal");
    ru["drives.kind.local"] = QString::fromUtf8("Внутренний");
    en["drives.kind.removable"] = QString::fromUtf8("Removable");
    ru["drives.kind.removable"] = QString::fromUtf8("Съёмный");
    en["drives.kind.network"] = QString::fromUtf8("Network");
    ru["drives.kind.network"] = QString::fromUtf8("Сетевой");
    en["drives.kind.optical"] = QString::fromUtf8("Optical");
    ru["drives.kind.optical"] = QString::fromUtf8("Оптический");
    en["drives.almost_full"] = QString::fromUtf8("Almost full");
    ru["drives.almost_full"] = QString::fromUtf8("Почти заполнен");
    en["drives.folder"] = QString::fromUtf8("Scan a specific folder…");
    ru["drives.folder"] = QString::fromUtf8("Сканировать папку…");
    en["drives.folder_hint"] = QString::fromUtf8("Faster than a full drive");
    ru["drives.folder_hint"] = QString::fromUtf8("Быстрее, чем весь диск");
    en["drives.ready"] = QString::fromUtf8("Ready to scan");
    ru["drives.ready"] = QString::fromUtf8("Готово к сканированию");
    en["drives.scan_button"] = QString::fromUtf8("Scan {drive}");
    ru["drives.scan_button"] = QString::fromUtf8("Сканировать {drive}");
    en["drives.none"] = QString::fromUtf8("No drives found");
    en["drives.pick"] = QString::fromUtf8("Pick one or more drives");
    en["drives.scan_many"] = QString::fromUtf8("Scan {count} drives");
    en["drives.count"] = QString::fromUtf8("{count} drives");
    ru["drives.none"] = QString::fromUtf8("Диски не найдены");
    ru["drives.pick"] = QString::fromUtf8("Выберите один или несколько дисков");
    ru["drives.scan_many"] = QString::fromUtf8("Сканировать диски: {count}");
    ru["drives.count"] = QString::fromUtf8("Дисков: {count}");
    en["admin.note"] = QString::fromUtf8("Protected system folders need administrator rights. Totals may be lower than Windows reports.");
    ru["admin.note"] = QString::fromUtf8("Для защищённых системных папок нужны права администратора. Итоги могут быть меньше, чем показывает Windows.");
    en["admin.restart"] = QString::fromUtf8("Restart as administrator");
    ru["admin.restart"] = QString::fromUtf8("Перезапустить от имени администратора");
    en["fda.note"] = QString::fromUtf8("Without Full Disk Access, macOS will ask about protected folders, and some will be skipped.");
    ru["fda.note"] = QString::fromUtf8("Без «Доступа ко всему диску» macOS будет спрашивать о защищённых папках, а часть из них будет пропущена.");
    en["fda.open"] = QString::fromUtf8("Open System Settings");
    ru["fda.open"] = QString::fromUtf8("Открыть Системные настройки");
    en["scan.title"] = QString::fromUtf8("Scanning {name}");
    ru["scan.title"] = QString::fromUtf8("Сканирование: {name}");
    en["scan.items"] = QString::fromUtf8("Items");
    ru["scan.items"] = QString::fromUtf8("Элементы");
    en["scan.accounted"] = QString::fromUtf8("Accounted");
    ru["scan.accounted"] = QString::fromUtf8("Учтено");
    en["scan.elapsed"] = QString::fromUtf8("Elapsed");
    ru["scan.elapsed"] = QString::fromUtf8("Прошло");
    en["scan.throughput"] = QString::fromUtf8("Throughput");
    ru["scan.throughput"] = QString::fromUtf8("Скорость");
    en["scan.per_sec"] = QString::fromUtf8("/s");
    ru["scan.per_sec"] = QString::fromUtf8("/с");
    en["progress.scanning_items"] = QString::fromUtf8("Scanning items");
    ru["progress.scanning_items"] = QString::fromUtf8("Сканирование");
    en["progress.accounted"] = QString::fromUtf8("{accounted} of ~{total}");
    ru["progress.accounted"] = QString::fromUtf8("{accounted} из ~{total}");
    en["progress.building_chart"] = QString::fromUtf8("Building chart…");
    ru["progress.building_chart"] = QString::fromUtf8("Построение диаграммы…");
    en["results.back"] = QString::fromUtf8("Back");
    ru["results.back"] = QString::fromUtf8("Назад");
    en["results.root"] = QString::fromUtf8("Back to the top");
    ru["results.root"] = QString::fromUtf8("К началу");
    en["results.rescan"] = QString::fromUtf8("Rescan");
    ru["results.rescan"] = QString::fromUtf8("Пересканировать");
    en["results.size"] = QString::fromUtf8("Size");
    ru["results.size"] = QString::fromUtf8("Размер");
    en["results.on_disk"] = QString::fromUtf8("On disk");
    ru["results.on_disk"] = QString::fromUtf8("На диске");
    en["results.size_tip"] = QString::fromUtf8("Draw the chart from file sizes");
    ru["results.size_tip"] = QString::fromUtf8("Строить диаграмму по размеру файлов");
    en["results.on_disk_tip"] = QString::fromUtf8("Draw the chart from the space files take on disk");
    ru["results.on_disk_tip"] = QString::fromUtf8("Строить диаграмму по месту на диске");
    en["results.new_scan"] = QString::fromUtf8("New scan");
    ru["results.new_scan"] = QString::fromUtf8("Новое сканирование");
    en["center.percent_of"] = QString::fromUtf8("{pct}% of {name}");
    ru["center.percent_of"] = QString::fromUtf8("{pct}% от {name}");
    en["center.used_free"] = QString::fromUtf8("{used} used · {free} free");
    ru["center.used_free"] = QString::fromUtf8("{used} занято · {free} свободно");
    en["center.items"] = QString::fromUtf8("{count} items");
    ru["center.items"] = QString::fromUtf8("Элементов: {count}");
    en["center.items_up"] = QString::fromUtf8("{count} items · click to go up");
    ru["center.items_up"] = QString::fromUtf8("Элементов: {count} · нажмите, чтобы выйти");
    en["chart.small_items"] = QString::fromUtf8("{count} small items");
    ru["chart.small_items"] = QString::fromUtf8("Мелкие элементы: {count}");
    en["legend.folders"] = QString::fromUtf8("Folders");
    ru["legend.folders"] = QString::fromUtf8("Папки");
    en["legend.video"] = QString::fromUtf8("Video");
    ru["legend.video"] = QString::fromUtf8("Видео");
    en["legend.image"] = QString::fromUtf8("Image");
    ru["legend.image"] = QString::fromUtf8("Изображения");
    en["legend.audio"] = QString::fromUtf8("Audio");
    ru["legend.audio"] = QString::fromUtf8("Аудио");
    en["legend.archive"] = QString::fromUtf8("Archive");
    ru["legend.archive"] = QString::fromUtf8("Архивы");
    en["legend.document"] = QString::fromUtf8("Document");
    ru["legend.document"] = QString::fromUtf8("Документы");
    en["legend.code"] = QString::fromUtf8("Code");
    ru["legend.code"] = QString::fromUtf8("Код");
    en["legend.executable"] = QString::fromUtf8("Executable");
    ru["legend.executable"] = QString::fromUtf8("Программы");
    en["legend.database"] = QString::fromUtf8("Database");
    ru["legend.database"] = QString::fromUtf8("Базы данных");
    en["legend.font"] = QString::fromUtf8("Font");
    ru["legend.font"] = QString::fromUtf8("Шрифты");
    en["legend.other"] = QString::fromUtf8("Other");
    ru["legend.other"] = QString::fromUtf8("Другое");
    en["legend.inaccessible"] = QString::fromUtf8("Inaccessible");
    ru["legend.inaccessible"] = QString::fromUtf8("Нет доступа");
    en["legend.free"] = QString::fromUtf8("Free space");
    ru["legend.free"] = QString::fromUtf8("Свободно");
    en["status.files"] = QString::fromUtf8("{count} files");
    ru["status.files"] = QString::fromUtf8("Файлов: {count}");
    en["status.summary"] = QString::fromUtf8("· scanned in {time} · right-click for actions");
    ru["status.summary"] = QString::fromUtf8("· сканирование заняло {time} · правый клик — действия");
    en["status.sizes"] = QString::fromUtf8("{size} · {on_disk} on disk");
    ru["status.sizes"] = QString::fromUtf8("{size} · {on_disk} на диске");
    en["status.run_as_admin"] = QString::fromUtf8("run as administrator to see these files");
    ru["status.run_as_admin"] = QString::fromUtf8("запустите от имени администратора, чтобы увидеть эти файлы");
    en["status.allow_fda"] = QString::fromUtf8("allow Full Disk Access to see these files");
    ru["status.allow_fda"] = QString::fromUtf8("включите «Доступ ко всему диску», чтобы увидеть эти файлы");
    en["status.click_show"] = QString::fromUtf8("click to show them");
    ru["status.click_show"] = QString::fromUtf8("нажмите, чтобы показать");
    en["status.skipped"] = QString::fromUtf8("{count} folders skipped");
    ru["status.skipped"] = QString::fromUtf8("Пропущено папок: {count}");
    en["menu.sizes"] = QString::fromUtf8("{size} · {on_disk} on disk");
    ru["menu.sizes"] = QString::fromUtf8("{size} · {on_disk} на диске");
    en["actions.show_in_explorer"] = QString::fromUtf8("Show in Explorer");
    ru["actions.show_in_explorer"] = QString::fromUtf8("Показать в проводнике");
    en["actions.show_in_finder"] = QString::fromUtf8("Show in Finder");
    ru["actions.show_in_finder"] = QString::fromUtf8("Показать в Finder");
    en["actions.show_in_file_manager"] = QString::fromUtf8("Show in file manager");
    ru["actions.show_in_file_manager"] = QString::fromUtf8("Показать в файловом менеджере");
    en["actions.copy_path"] = QString::fromUtf8("Copy path");
    ru["actions.copy_path"] = QString::fromUtf8("Копировать путь");
    en["actions.delete"] = QString::fromUtf8("Delete");
    ru["actions.delete"] = QString::fromUtf8("Удалить");
    en["actions.delete_tip"] = QString::fromUtf8("Move to the Recycle Bin");
    en["actions.delete_permanently"] = QString::fromUtf8("Permanently delete…");
    en["actions.delete_permanently_confirm"] = QString::fromUtf8("Delete permanently");
    ru["actions.delete_tip"] = QString::fromUtf8("Переместить в корзину");
    ru["actions.delete_permanently"] = QString::fromUtf8("Удалить навсегда…");
    ru["actions.delete_permanently_confirm"] = QString::fromUtf8("Удалить навсегда");
    en["actions.cancel"] = QString::fromUtf8("Cancel");
    ru["actions.cancel"] = QString::fromUtf8("Отмена");
    en["actions.close"] = QString::fromUtf8("Close");
    ru["actions.close"] = QString::fromUtf8("Закрыть");
    en["delete.confirm_title"] = QString::fromUtf8("Confirm Deletion");
    ru["delete.confirm_title"] = QString::fromUtf8("Подтверждение удаления");
    en["delete.confirm_file"] = QString::fromUtf8("Permanently delete the file \"{name}\" ({size})?");
    ru["delete.confirm_file"] = QString::fromUtf8("Удалить файл «{name}» ({size}) безвозвратно?");
    en["delete.confirm_folder"] = QString::fromUtf8("Permanently delete the folder \"{name}\" and all its contents ({size})?");
    ru["delete.confirm_folder"] = QString::fromUtf8("Удалить папку «{name}» со всем содержимым ({size}) безвозвратно?");
    en["delete.cannot_undo"] = QString::fromUtf8("This action cannot be undone.");
    ru["delete.cannot_undo"] = QString::fromUtf8("Это действие нельзя отменить.");
    en["delete.error_title"] = QString::fromUtf8("Delete Failed");
    ru["delete.error_title"] = QString::fromUtf8("Ошибка удаления");
    en["errors.scan_failed"] = QString::fromUtf8("Scan failed: {message}");
    ru["errors.scan_failed"] = QString::fromUtf8("Ошибка сканирования: {message}");
    en["errors.delete_in_use"] = QString::fromUtf8("The file or folder could not be deleted. It may be in use by another program.");
    ru["errors.delete_in_use"] = QString::fromUtf8("Не удалось удалить файл или папку. Возможно, он используется другой программой.");
    en["settings.title"] = QString::fromUtf8("Settings");
    ru["settings.title"] = QString::fromUtf8("Настройки");
    en["settings.language"] = QString::fromUtf8("Language");
    ru["settings.language"] = QString::fromUtf8("Язык");
    en["settings.chart"] = QString::fromUtf8("Chart");
    ru["settings.chart"] = QString::fromUtf8("Диаграмма");
    en["settings.chart_labels"] = QString::fromUtf8("Show file and folder names");
    ru["settings.chart_labels"] = QString::fromUtf8("Показывать имена файлов и папок");
    en["settings.scan"] = QString::fromUtf8("Scan");
    ru["settings.scan"] = QString::fromUtf8("Сканирование");
    en["settings.scan_music"] = QString::fromUtf8("Play music during scans");
    ru["settings.scan_music"] = QString::fromUtf8("Музыка во время сканирования");
#ifdef SCANDISKO_DEV_TOOLS
    en["settings.endless_scan"] = QString::fromUtf8("Endless scan (developer): the scan screen stays until Cancel");
    ru["settings.endless_scan"] = QString::fromUtf8("Бесконечное сканирование (для разработки): экран сканирования до отмены");
#endif

    m_translations["en"] = en;
    m_translations["ru"] = ru;
}
