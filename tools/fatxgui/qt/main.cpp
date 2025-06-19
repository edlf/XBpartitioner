// fatxgui for Linux: a window for fatxtool's work, made with Qt

#include <QApplication>
#include <QIcon>

#include <locale.h>

#include "main_window.hpp"
#include "qt_util.hpp"

using namespace fatxgui;

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    // Qt takes the system's locale: numbers keep the "." the messages and
    // the typed sizes use (QString::toDouble reads it whatever the locale)
    setlocale(LC_NUMERIC, "C");
    QApplication::setApplicationName("fatxgui");
    QApplication::setWindowIcon(QIcon::fromTheme("drive-harddisk"));
    // Closing the main window ends it, whatever else is open
    QApplication::setQuitOnLastWindowClosed(false);

    int result = 0;
    {
        MainWindow window; // Waits for a running job when destroyed
        window.show();
        // An image on the command line opens at once
        const QStringList arguments = QApplication::arguments();
        if (arguments.size() >= 2)
        {
            window.OpenImage(qpath(arguments[1]));
        }
        result = app.exec();
    }
    return result;
}
