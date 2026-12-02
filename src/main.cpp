#include <QApplication>
#include <QIcon>
#include <QTimer>
#include "state/app_state.h"
#include "widgets/main_window.h"
#include "widgets/theme.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("Scandisko");
    app.setWindowIcon(QIcon(":/icon.png"));
    Theme::apply();

    AppState state;
    MainWindow window(&state);
    window.show();

    // "--scan <path>": start scanning right away (used when the app restarts
    // itself as administrator).
    const QStringList args = app.arguments();
    const qsizetype at = args.indexOf(QStringLiteral("--scan"));
    if (at >= 0 && at + 1 < args.size()) {
        const QString path = args.at(at + 1);
        QTimer::singleShot(0, &state, [&state, path]() { state.startScan(path); });
    }

    return app.exec();
}
