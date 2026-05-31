#include <QApplication>
#include "state/app_state.h"
#include "widgets/main_window.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("Scandisko");

    AppState state;
    MainWindow window(&state);
    window.show();

    return app.exec();
}
