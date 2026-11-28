#include <QApplication>
#include <QIcon>
#include "state/app_state.h"
#include "widgets/main_window.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("Scandisko");
    app.setWindowIcon(QIcon(":/icon.png"));

    AppState state;
    MainWindow window(&state);
    window.show();

    return app.exec();
}
