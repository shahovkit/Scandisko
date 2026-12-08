#include <QApplication>
#include <QIcon>
#include <QTimer>
#include <QTranslator>
#include "state/app_state.h"
#include "widgets/main_window.h"
#include "widgets/theme.h"

#ifdef Q_OS_MACOS
// Qt titles the app menu's settings item "Preferences...", the name macOS
// used before Ventura, and reads that title through Qt's translations.
// This supplies the current name; the rest of the app menu is Qt's.
class AppMenuTitles : public QTranslator {
public:
    bool isEmpty() const override { return false; }
    QString translate(const char* context, const char* sourceText, const char*, int) const override {
        if (qstrcmp(sourceText, "Preferences...") == 0
                && (qstrcmp(context, "MAC_APPLICATION_MENU") == 0 || qstrcmp(context, "QMenuBar") == 0))
            return QString::fromUtf8("Settings…");
        return {};
    }
};
#endif

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
#ifdef Q_OS_MACOS
    AppMenuTitles appMenuTitles;
    app.installTranslator(&appMenuTitles);
#endif
    app.setApplicationName(QStringLiteral("Scandisko"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icon.png")));
    Theme::apply();

    AppState state;
    MainWindow window(&state);
    window.show();

    // "--scan <path> [<path>...]": start scanning right away (used when the
    // app restarts itself as administrator).
    const QStringList args = app.arguments();
    const qsizetype at = args.indexOf(QStringLiteral("--scan"));
    if (at >= 0) {
        QStringList paths;
        for (qsizetype i = at + 1; i < args.size() && !args.at(i).startsWith(QLatin1String("--")); ++i)
            paths << args.at(i);
        if (!paths.isEmpty())
            QTimer::singleShot(0, &state, [&state, paths]() { state.startScan(paths); });
    }

    return app.exec();
}
