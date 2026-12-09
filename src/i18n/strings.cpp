#include "i18n/strings.h"
#include <initializer_list>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

// Every text of the app: key, English, Russian.
struct Translation {
    const char16_t* key;
    const char16_t* en;
    const char16_t* ru;
};

constexpr Translation Translations[] = {
    {u"toolbar.scan", u"Scan", u"Сканировать"},
    {u"toolbar.cancel", u"Cancel", u"Отмена"},
    {u"toolbar.settings", u"Settings", u"Настройки"},
    {u"menu.open_settings", u"Open Settings…", u"Открыть настройки…"},
    {u"window.minimize", u"Minimize", u"Свернуть"},
    {u"window.maximize", u"Maximize", u"Развернуть"},
    {u"window.restore", u"Restore Down", u"Свернуть в окно"},
    {u"window.close", u"Close", u"Закрыть"},
    {u"drives.eyebrow", u"New scan", u"Новое сканирование"},
    {u"drives.select", u"Select drives to scan", u"Выберите диски для сканирования"},
    {u"drives.free_of", u"{free} free of {total}", u"{free} свободно из {total}"},
    {u"drives.local_disk", u"Local Disk", u"Локальный диск"},
    {u"drives.kind.system", u"System", u"Системный"},
    {u"drives.kind.local", u"Internal", u"Внутренний"},
    {u"drives.kind.removable", u"Removable", u"Съёмный"},
    {u"drives.kind.network", u"Network", u"Сетевой"},
    {u"drives.kind.optical", u"Optical", u"Оптический"},
    {u"drives.almost_full", u"Almost full", u"Почти заполнен"},
    {u"drives.folder", u"Scan a specific folder…", u"Сканировать папку…"},
    {u"drives.folder_hint", u"Faster than a full drive", u"Быстрее, чем весь диск"},
    {u"drives.ready", u"Ready to scan", u"Готово к сканированию"},
    {u"drives.scan_button", u"Scan {drive}", u"Сканировать {drive}"},
    {u"drives.none", u"No drives found", u"Диски не найдены"},
    {u"drives.pick", u"Pick one or more drives", u"Выберите один или несколько дисков"},
    {u"drives.scan_many", u"Scan {count} drives", u"Сканировать диски: {count}"},
    {u"drives.count", u"{count} drives", u"Дисков: {count}"},
    {u"admin.note",
     u"Protected system folders need administrator rights. Totals may be lower than Windows reports.",
     u"Для защищённых системных папок нужны права администратора. Итоги могут быть меньше, чем показывает "
     u"Windows."},
    {u"admin.restart", u"Restart as administrator", u"Перезапустить от имени администратора"},
    {u"fda.note",
     u"Without Full Disk Access, macOS will ask about protected folders, and some will be skipped.",
     u"Без «Доступа ко всему диску» macOS будет спрашивать о защищённых папках, а часть из них будет "
     u"пропущена."},
    {u"fda.open", u"Open System Settings", u"Открыть Системные настройки"},
    {u"scan.title", u"Scanning {name}", u"Сканирование: {name}"},
    {u"scan.items", u"Items", u"Элементы"},
    {u"scan.accounted", u"Accounted", u"Учтено"},
    {u"scan.elapsed", u"Elapsed", u"Прошло"},
    {u"scan.throughput", u"Throughput", u"Скорость"},
    {u"scan.per_sec", u"/s", u"/с"},
    {u"progress.scanning_items", u"Scanning items", u"Сканирование"},
    {u"progress.accounted", u"{accounted} of ~{total}", u"{accounted} из ~{total}"},
    {u"progress.building_chart", u"Building chart…", u"Построение диаграммы…"},
    {u"results.back", u"Back", u"Назад"},
    {u"results.root", u"Back to the top", u"К началу"},
    {u"results.rescan", u"Rescan", u"Пересканировать"},
    {u"results.new_scan", u"New scan", u"Новое сканирование"},
    {u"center.percent_of", u"{pct}% of {name}", u"{pct}% от {name}"},
    {u"center.used_free", u"{used} used · {free} free", u"{used} занято · {free} свободно"},
    {u"center.items", u"{count} items", u"Элементов: {count}"},
    {u"center.items_up", u"{count} items · click to go up", u"Элементов: {count} · нажмите, чтобы выйти"},
    {u"chart.small_items", u"{count} small items", u"Мелкие элементы: {count}"},
    {u"legend.folders", u"Folders", u"Папки"},
    {u"legend.video", u"Video", u"Видео"},
    {u"legend.image", u"Image", u"Изображения"},
    {u"legend.audio", u"Audio", u"Аудио"},
    {u"legend.archive", u"Archive", u"Архивы"},
    {u"legend.document", u"Document", u"Документы"},
    {u"legend.code", u"Code", u"Код"},
    {u"legend.executable", u"Executable", u"Программы"},
    {u"legend.database", u"Database", u"Базы данных"},
    {u"legend.font", u"Font", u"Шрифты"},
    {u"legend.other", u"Other", u"Другое"},
    {u"legend.inaccessible", u"Inaccessible", u"Нет доступа"},
    {u"legend.free", u"Free space", u"Свободно"},
    {u"status.files", u"{count} files", u"Файлов: {count}"},
    {u"status.summary", u"· scanned in {time} · right-click for actions",
     u"· сканирование заняло {time} · правый клик — действия"},
    {u"status.run_as_admin", u"run as administrator to see these files",
     u"запустите от имени администратора, чтобы увидеть эти файлы"},
    {u"status.allow_fda", u"allow Full Disk Access to see these files",
     u"включите «Доступ ко всему диску», чтобы увидеть эти файлы"},
    {u"status.click_show", u"click to show them", u"нажмите, чтобы показать"},
    {u"status.skipped", u"{count} folders skipped", u"Пропущено папок: {count}"},
    {u"actions.show_in_explorer", u"Show in Explorer", u"Показать в проводнике"},
    {u"actions.show_in_finder", u"Show in Finder", u"Показать в Finder"},
    {u"actions.show_in_file_manager", u"Show in file manager", u"Показать в файловом менеджере"},
    {u"actions.copy_path", u"Copy path", u"Копировать путь"},
    {u"actions.delete", u"Delete", u"Удалить"},
    {u"actions.delete_tip", u"Move to the Recycle Bin", u"Переместить в корзину"},
    {u"actions.delete_permanently", u"Permanently delete…", u"Удалить навсегда…"},
    {u"actions.delete_permanently_confirm", u"Delete permanently", u"Удалить навсегда"},
    {u"actions.cancel", u"Cancel", u"Отмена"},
    {u"actions.close", u"Close", u"Закрыть"},
    {u"delete.confirm_title", u"Confirm Deletion", u"Подтверждение удаления"},
    {u"delete.confirm_file", u"Permanently delete the file \"{name}\" ({size})?",
     u"Удалить файл «{name}» ({size}) безвозвратно?"},
    {u"delete.confirm_folder", u"Permanently delete the folder \"{name}\" and all its contents ({size})?",
     u"Удалить папку «{name}» со всем содержимым ({size}) безвозвратно?"},
    {u"delete.cannot_undo", u"This action cannot be undone.", u"Это действие нельзя отменить."},
    {u"delete.error_title", u"Delete Failed", u"Ошибка удаления"},
    {u"errors.scan_failed", u"Scan failed: {message}", u"Ошибка сканирования: {message}"},
    {u"errors.delete_in_use",
     u"The file or folder could not be deleted. It may be in use by another program.",
     u"Не удалось удалить файл или папку. Возможно, он используется другой программой."},
    {u"settings.title", u"Settings", u"Настройки"},
    {u"settings.language", u"Language", u"Язык"},
    {u"settings.chart", u"Chart", u"Диаграмма"},
    {u"settings.chart_labels", u"Show file and folder names", u"Показывать имена файлов и папок"},
    {u"settings.scan", u"Scan", u"Сканирование"},
    {u"settings.about", u"About", u"О программе"},
    {u"settings.version", u"Scandisko {version}", u"Scandisko {version}"},
    {u"settings.copyright", u"© 2026 Shakhov Nikita · Free software under the GNU GPL v3",
     u"© 2026 Shakhov Nikita · Свободная программа под лицензией GNU GPL v3"},
    {u"settings.licenses", u"Licenses…", u"Лицензии…"},
    {u"licenses.title", u"Licenses", u"Лицензии"},
    {u"licenses.notice", u"Scandisko", u"Scandisko"},
    {u"licenses.gpl", u"GNU GPL v3", u"GNU GPL v3"},
    {u"licenses.lgpl", u"Qt: GNU LGPL v3", u"Qt: GNU LGPL v3"},
    {u"licenses.about_qt", u"About Qt", u"О Qt"},
#ifdef SCANDISKO_DEV_TOOLS
    {u"settings.endless_scan", u"Endless scan (developer): the scan screen stays until Cancel",
     u"Бесконечное сканирование (для разработки): экран сканирования до отмены"},
#endif
};

} // namespace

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
    for (const Translation& t : Translations) {
        const QString key = QString::fromUtf16(t.key);
        en.insert(key, QString::fromUtf16(t.en));
        ru.insert(key, QString::fromUtf16(t.ru));
    }
    m_translations[u"en"_s] = std::move(en);
    m_translations[u"ru"_s] = std::move(ru);
}
