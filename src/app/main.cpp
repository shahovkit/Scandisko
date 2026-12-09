#include "app/main_window.h"
#include "state/app_state.h"
#include "ui/style/theme.h"
#include <QApplication>
#include <QIcon>
#include <QTimer>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Scandisko"));
    app.setApplicationVersion(QStringLiteral(SCANDISKO_VERSION));   // project(VERSION) in CMakeLists.txt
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
        if (!paths.isEmpty()) QTimer::singleShot(0, &state, [&state, paths] { state.startScan(paths); });
    }

    return app.exec();
}
