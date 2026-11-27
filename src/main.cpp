#include "geo/TimeZoneDb.h"
#include "ui/MainWindow.h"
#include "ui/Theme.h"

#include <QApplication>
#include <QFile>
#include <QPixmap>
#include <QTimer>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

int main(int argc, char* argv[])
{
#ifdef Q_OS_WIN
    // Snapshot runs are unattended: if one crashes, end it quietly instead of showing the
    // Windows "stopped working" dialog on the desktop.
    for (int i = 1; i < argc; ++i)
        if (qstrcmp(argv[i], "--snapshot") == 0) {
            SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
            break;
        }
#endif
    QApplication app(argc, argv);
    QApplication::setOrganizationName("DracoVed");
    QApplication::setApplicationName("DracoVed");
    QApplication::setApplicationVersion("0.1.0");
    theme::apply(app);

    geo::initTzdb(QApplication::applicationDirPath() + "/tzdata");

    MainWindow w;
    // --snapshot out.png [view options]: render the window off-screen (never shown, no focus taken),
    // save a picture of it and quit; settings are not saved. Used to check the UI without a pop-up.
    const QStringList args = QApplication::arguments();
    const int si = args.indexOf("--snapshot");
    if (si >= 0 && si + 1 < args.size()) {
        const QString out = args[si + 1];
        w.setAttribute(Qt::WA_DontShowOnScreen);
        w.setWindowState(Qt::WindowNoState);
        w.resize(1920, 1040);
        w.applySnapshotArgs(args);
        w.show();
        QTimer::singleShot(2500, &w, [&w, out, args] {
            const QString probe = w.snapshotProbe(args);
            if (!probe.isEmpty()) {
                QFile f(out + ".probe.txt");
                if (f.open(QIODevice::WriteOnly | QIODevice::Text)) f.write(probe.toUtf8());
            }
            const QPixmap pm = w.grab();
            const bool ok = pm.save(out, "PNG");
            if (!ok) {   // say why next to the requested file
                QFile log(out + ".log");
                if (log.open(QIODevice::WriteOnly | QIODevice::Text))
                    log.write(QStringLiteral("snapshot failed: %1 x %2, null=%3\n").arg(pm.width()).arg(pm.height()).arg(pm.isNull()).toUtf8());
            }
            QApplication::quit();
        });
        return app.exec();
    }
    w.show();
    return app.exec();
}
