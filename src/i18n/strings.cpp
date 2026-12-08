#include "i18n/strings.h"
#include <initializer_list>
#include <utility>

using namespace Qt::StringLiterals;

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

QString Strings::t(QAnyStringView key, std::initializer_list<Arg> params) const {
    const auto& map = m_translations.value(m_lang, m_translations[u"en"_s]);
    const QString keyString = key.toString();
    QString result = map.value(keyString, keyString);
    for (const Arg& param : params) result.replace(u'{' + param.name.toString() + u'}', param.value);
    return result;
}

void Strings::initTranslations() {
    QMap<QString, QString> en;
    QMap<QString, QString> ru;
    en[u"toolbar.scan"_s] = u"Scan"_s;
    ru[u"toolbar.scan"_s] = u"Сканировать"_s;
    en[u"toolbar.cancel"_s] = u"Cancel"_s;
    ru[u"toolbar.cancel"_s] = u"Отмена"_s;
    en[u"toolbar.settings"_s] = u"Settings"_s;
    ru[u"toolbar.settings"_s] = u"Настройки"_s;
    en[u"window.minimize"_s] = u"Minimize"_s;
    ru[u"window.minimize"_s] = u"Свернуть"_s;
    en[u"window.maximize"_s] = u"Maximize"_s;
    ru[u"window.maximize"_s] = u"Развернуть"_s;
    en[u"window.restore"_s] = u"Restore Down"_s;
    ru[u"window.restore"_s] = u"Свернуть в окно"_s;
    en[u"window.close"_s] = u"Close"_s;
    ru[u"window.close"_s] = u"Закрыть"_s;
    en[u"drives.eyebrow"_s] = u"New scan"_s;
    ru[u"drives.eyebrow"_s] = u"Новое сканирование"_s;
    en[u"drives.select"_s] = u"Select drives to scan"_s;
    ru[u"drives.select"_s] = u"Выберите диски для сканирования"_s;
    en[u"drives.free_of"_s] = u"{free} free of {total}"_s;
    ru[u"drives.free_of"_s] = u"{free} свободно из {total}"_s;
    en[u"drives.local_disk"_s] = u"Local Disk"_s;
    ru[u"drives.local_disk"_s] = u"Локальный диск"_s;
    en[u"drives.kind.system"_s] = u"System"_s;
    ru[u"drives.kind.system"_s] = u"Системный"_s;
    en[u"drives.kind.local"_s] = u"Internal"_s;
    ru[u"drives.kind.local"_s] = u"Внутренний"_s;
    en[u"drives.kind.removable"_s] = u"Removable"_s;
    ru[u"drives.kind.removable"_s] = u"Съёмный"_s;
    en[u"drives.kind.network"_s] = u"Network"_s;
    ru[u"drives.kind.network"_s] = u"Сетевой"_s;
    en[u"drives.kind.optical"_s] = u"Optical"_s;
    ru[u"drives.kind.optical"_s] = u"Оптический"_s;
    en[u"drives.almost_full"_s] = u"Almost full"_s;
    ru[u"drives.almost_full"_s] = u"Почти заполнен"_s;
    en[u"drives.folder"_s] = u"Scan a specific folder…"_s;
    ru[u"drives.folder"_s] = u"Сканировать папку…"_s;
    en[u"drives.folder_hint"_s] = u"Faster than a full drive"_s;
    ru[u"drives.folder_hint"_s] = u"Быстрее, чем весь диск"_s;
    en[u"drives.ready"_s] = u"Ready to scan"_s;
    ru[u"drives.ready"_s] = u"Готово к сканированию"_s;
    en[u"drives.scan_button"_s] = u"Scan {drive}"_s;
    ru[u"drives.scan_button"_s] = u"Сканировать {drive}"_s;
    en[u"drives.none"_s] = u"No drives found"_s;
    en[u"drives.pick"_s] = u"Pick one or more drives"_s;
    en[u"drives.scan_many"_s] = u"Scan {count} drives"_s;
    en[u"drives.count"_s] = u"{count} drives"_s;
    ru[u"drives.none"_s] = u"Диски не найдены"_s;
    ru[u"drives.pick"_s] = u"Выберите один или несколько дисков"_s;
    ru[u"drives.scan_many"_s] = u"Сканировать диски: {count}"_s;
    ru[u"drives.count"_s] = u"Дисков: {count}"_s;
    en[u"admin.note"_s] =
        u"Protected system folders need administrator rights. Totals may be lower than Windows reports."_s;
    ru[u"admin.note"_s] =
        u"Для защищённых системных папок нужны права администратора. Итоги могут быть меньше, чем показывает Windows."_s;
    en[u"admin.restart"_s] = u"Restart as administrator"_s;
    ru[u"admin.restart"_s] = u"Перезапустить от имени администратора"_s;
    en[u"fda.note"_s] =
        u"Without Full Disk Access, macOS will ask about protected folders, and some will be skipped."_s;
    ru[u"fda.note"_s] =
        u"Без «Доступа ко всему диску» macOS будет спрашивать о защищённых папках, а часть из них будет пропущена."_s;
    en[u"fda.open"_s] = u"Open System Settings"_s;
    ru[u"fda.open"_s] = u"Открыть Системные настройки"_s;
    en[u"scan.title"_s] = u"Scanning {name}"_s;
    ru[u"scan.title"_s] = u"Сканирование: {name}"_s;
    en[u"scan.items"_s] = u"Items"_s;
    ru[u"scan.items"_s] = u"Элементы"_s;
    en[u"scan.accounted"_s] = u"Accounted"_s;
    ru[u"scan.accounted"_s] = u"Учтено"_s;
    en[u"scan.elapsed"_s] = u"Elapsed"_s;
    ru[u"scan.elapsed"_s] = u"Прошло"_s;
    en[u"scan.throughput"_s] = u"Throughput"_s;
    ru[u"scan.throughput"_s] = u"Скорость"_s;
    en[u"scan.per_sec"_s] = u"/s"_s;
    ru[u"scan.per_sec"_s] = u"/с"_s;
    en[u"progress.scanning_items"_s] = u"Scanning items"_s;
    ru[u"progress.scanning_items"_s] = u"Сканирование"_s;
    en[u"progress.accounted"_s] = u"{accounted} of ~{total}"_s;
    ru[u"progress.accounted"_s] = u"{accounted} из ~{total}"_s;
    en[u"progress.building_chart"_s] = u"Building chart…"_s;
    ru[u"progress.building_chart"_s] = u"Построение диаграммы…"_s;
    en[u"results.back"_s] = u"Back"_s;
    ru[u"results.back"_s] = u"Назад"_s;
    en[u"results.root"_s] = u"Back to the top"_s;
    ru[u"results.root"_s] = u"К началу"_s;
    en[u"results.rescan"_s] = u"Rescan"_s;
    ru[u"results.rescan"_s] = u"Пересканировать"_s;
    en[u"results.size"_s] = u"Size"_s;
    ru[u"results.size"_s] = u"Размер"_s;
    en[u"results.on_disk"_s] = u"On disk"_s;
    ru[u"results.on_disk"_s] = u"На диске"_s;
    en[u"results.size_tip"_s] = u"Draw the chart from file sizes"_s;
    ru[u"results.size_tip"_s] = u"Строить диаграмму по размеру файлов"_s;
    en[u"results.on_disk_tip"_s] = u"Draw the chart from the space files take on disk"_s;
    ru[u"results.on_disk_tip"_s] = u"Строить диаграмму по месту на диске"_s;
    en[u"results.new_scan"_s] = u"New scan"_s;
    ru[u"results.new_scan"_s] = u"Новое сканирование"_s;
    en[u"center.percent_of"_s] = u"{pct}% of {name}"_s;
    ru[u"center.percent_of"_s] = u"{pct}% от {name}"_s;
    en[u"center.used_free"_s] = u"{used} used · {free} free"_s;
    ru[u"center.used_free"_s] = u"{used} занято · {free} свободно"_s;
    en[u"center.items"_s] = u"{count} items"_s;
    ru[u"center.items"_s] = u"Элементов: {count}"_s;
    en[u"center.items_up"_s] = u"{count} items · click to go up"_s;
    ru[u"center.items_up"_s] = u"Элементов: {count} · нажмите, чтобы выйти"_s;
    en[u"chart.small_items"_s] = u"{count} small items"_s;
    ru[u"chart.small_items"_s] = u"Мелкие элементы: {count}"_s;
    en[u"legend.folders"_s] = u"Folders"_s;
    ru[u"legend.folders"_s] = u"Папки"_s;
    en[u"legend.video"_s] = u"Video"_s;
    ru[u"legend.video"_s] = u"Видео"_s;
    en[u"legend.image"_s] = u"Image"_s;
    ru[u"legend.image"_s] = u"Изображения"_s;
    en[u"legend.audio"_s] = u"Audio"_s;
    ru[u"legend.audio"_s] = u"Аудио"_s;
    en[u"legend.archive"_s] = u"Archive"_s;
    ru[u"legend.archive"_s] = u"Архивы"_s;
    en[u"legend.document"_s] = u"Document"_s;
    ru[u"legend.document"_s] = u"Документы"_s;
    en[u"legend.code"_s] = u"Code"_s;
    ru[u"legend.code"_s] = u"Код"_s;
    en[u"legend.executable"_s] = u"Executable"_s;
    ru[u"legend.executable"_s] = u"Программы"_s;
    en[u"legend.database"_s] = u"Database"_s;
    ru[u"legend.database"_s] = u"Базы данных"_s;
    en[u"legend.font"_s] = u"Font"_s;
    ru[u"legend.font"_s] = u"Шрифты"_s;
    en[u"legend.other"_s] = u"Other"_s;
    ru[u"legend.other"_s] = u"Другое"_s;
    en[u"legend.inaccessible"_s] = u"Inaccessible"_s;
    ru[u"legend.inaccessible"_s] = u"Нет доступа"_s;
    en[u"legend.free"_s] = u"Free space"_s;
    ru[u"legend.free"_s] = u"Свободно"_s;
    en[u"status.files"_s] = u"{count} files"_s;
    ru[u"status.files"_s] = u"Файлов: {count}"_s;
    en[u"status.summary"_s] = u"· scanned in {time} · right-click for actions"_s;
    ru[u"status.summary"_s] = u"· сканирование заняло {time} · правый клик — действия"_s;
    en[u"status.sizes"_s] = u"{size} · {on_disk} on disk"_s;
    ru[u"status.sizes"_s] = u"{size} · {on_disk} на диске"_s;
    en[u"status.run_as_admin"_s] = u"run as administrator to see these files"_s;
    ru[u"status.run_as_admin"_s] = u"запустите от имени администратора, чтобы увидеть эти файлы"_s;
    en[u"status.allow_fda"_s] = u"allow Full Disk Access to see these files"_s;
    ru[u"status.allow_fda"_s] = u"включите «Доступ ко всему диску», чтобы увидеть эти файлы"_s;
    en[u"status.click_show"_s] = u"click to show them"_s;
    ru[u"status.click_show"_s] = u"нажмите, чтобы показать"_s;
    en[u"status.skipped"_s] = u"{count} folders skipped"_s;
    ru[u"status.skipped"_s] = u"Пропущено папок: {count}"_s;
    en[u"menu.sizes"_s] = u"{size} · {on_disk} on disk"_s;
    ru[u"menu.sizes"_s] = u"{size} · {on_disk} на диске"_s;
    en[u"actions.show_in_explorer"_s] = u"Show in Explorer"_s;
    ru[u"actions.show_in_explorer"_s] = u"Показать в проводнике"_s;
    en[u"actions.show_in_finder"_s] = u"Show in Finder"_s;
    ru[u"actions.show_in_finder"_s] = u"Показать в Finder"_s;
    en[u"actions.show_in_file_manager"_s] = u"Show in file manager"_s;
    ru[u"actions.show_in_file_manager"_s] = u"Показать в файловом менеджере"_s;
    en[u"actions.copy_path"_s] = u"Copy path"_s;
    ru[u"actions.copy_path"_s] = u"Копировать путь"_s;
    en[u"actions.delete"_s] = u"Delete"_s;
    ru[u"actions.delete"_s] = u"Удалить"_s;
    en[u"actions.delete_tip"_s] = u"Move to the Recycle Bin"_s;
    en[u"actions.delete_permanently"_s] = u"Permanently delete…"_s;
    en[u"actions.delete_permanently_confirm"_s] = u"Delete permanently"_s;
    ru[u"actions.delete_tip"_s] = u"Переместить в корзину"_s;
    ru[u"actions.delete_permanently"_s] = u"Удалить навсегда…"_s;
    ru[u"actions.delete_permanently_confirm"_s] = u"Удалить навсегда"_s;
    en[u"actions.cancel"_s] = u"Cancel"_s;
    ru[u"actions.cancel"_s] = u"Отмена"_s;
    en[u"actions.close"_s] = u"Close"_s;
    ru[u"actions.close"_s] = u"Закрыть"_s;
    en[u"delete.confirm_title"_s] = u"Confirm Deletion"_s;
    ru[u"delete.confirm_title"_s] = u"Подтверждение удаления"_s;
    en[u"delete.confirm_file"_s] = u"Permanently delete the file \"{name}\" ({size})?"_s;
    ru[u"delete.confirm_file"_s] = u"Удалить файл «{name}» ({size}) безвозвратно?"_s;
    en[u"delete.confirm_folder"_s] =
        u"Permanently delete the folder \"{name}\" and all its contents ({size})?"_s;
    ru[u"delete.confirm_folder"_s] = u"Удалить папку «{name}» со всем содержимым ({size}) безвозвратно?"_s;
    en[u"delete.cannot_undo"_s] = u"This action cannot be undone."_s;
    ru[u"delete.cannot_undo"_s] = u"Это действие нельзя отменить."_s;
    en[u"delete.error_title"_s] = u"Delete Failed"_s;
    ru[u"delete.error_title"_s] = u"Ошибка удаления"_s;
    en[u"errors.scan_failed"_s] = u"Scan failed: {message}"_s;
    ru[u"errors.scan_failed"_s] = u"Ошибка сканирования: {message}"_s;
    en[u"errors.delete_in_use"_s] =
        u"The file or folder could not be deleted. It may be in use by another program."_s;
    ru[u"errors.delete_in_use"_s] =
        u"Не удалось удалить файл или папку. Возможно, он используется другой программой."_s;
    en[u"settings.title"_s] = u"Settings"_s;
    ru[u"settings.title"_s] = u"Настройки"_s;
    en[u"settings.language"_s] = u"Language"_s;
    ru[u"settings.language"_s] = u"Язык"_s;
    en[u"settings.chart"_s] = u"Chart"_s;
    ru[u"settings.chart"_s] = u"Диаграмма"_s;
    en[u"settings.chart_labels"_s] = u"Show file and folder names"_s;
    ru[u"settings.chart_labels"_s] = u"Показывать имена файлов и папок"_s;
    en[u"settings.scan"_s] = u"Scan"_s;
    ru[u"settings.scan"_s] = u"Сканирование"_s;
    en[u"settings.scan_music"_s] = u"Play music during scans"_s;
    ru[u"settings.scan_music"_s] = u"Музыка во время сканирования"_s;
#ifdef SCANDISKO_DEV_TOOLS
    en[u"settings.endless_scan"_s] = u"Endless scan (developer): the scan screen stays until Cancel"_s;
    ru[u"settings.endless_scan"_s] =
        u"Бесконечное сканирование (для разработки): экран сканирования до отмены"_s;
#endif

    m_translations[u"en"_s] = std::move(en);
    m_translations[u"ru"_s] = std::move(ru);
}
