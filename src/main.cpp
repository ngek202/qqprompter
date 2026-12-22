// A compact layer-shell teleprompter for Omarchy.

#include <QGuiApplication>
#include <QIcon>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

#include "backend.h"
#include "instance.h"
#include "overlaywindow.h"
#include "theme.h"
#include "translator.h"

int main(int argc, char *argv[]) {
    if (!qEnvironmentVariableIsSet("OMARCHY_LOOK_SCREENSHOT") && qEnvironmentVariable("QT_QPA_PLATFORM") != "offscreen") {
        qputenv("QT_QPA_PLATFORM", "wayland");
        qputenv("QT_WAYLAND_SHELL_INTEGRATION", "layer-shell");
    }
    QGuiApplication app(argc, argv);
    app.setApplicationName("teleprompter");
    app.setApplicationDisplayName("QQprompter");
    app.setApplicationVersion("0.2.0");

    const bool preview = qEnvironmentVariableIsSet("OMARCHY_LOOK_SCREENSHOT");
    const QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    Instance instance(runtime + "/qqprompter.sock");
    if (!preview) {
        if (runtime.isEmpty()) {
            qWarning("QQprompter: No per-user runtime directory.");
            return 1;
        }
        switch (instance.start(app.arguments().contains("--toggle"))) {
        case Instance::Result::Forwarded: return 0;
        case Instance::Result::Failed:
            qWarning("QQprompter: Could not contact or start the local reader.");
            return 1;
        case Instance::Result::Primary: break;
        }
    }

    // Matches the window to teleprompter.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon. The compiled-in copy covers
    // a run from build/, and needs qt6-svg's icon engine.
    app.setDesktopFileName("teleprompter");
    app.setWindowIcon(QIcon::fromTheme("teleprompter", QIcon(":/teleprompter.svg")));

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    const auto draft = preview ? QString()
        : QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/draft.json";
    Backend backend(draft);

    OverlayWindow placement;
    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (!window)
        return 1;
    window->setProperty("placement", QVariant::fromValue(&placement));
    placement.attach(window);
    placement.setEditing(backend.editing());
    window->show();
    if (!preview) {
        QObject::connect(&app, &QGuiApplication::lastWindowClosed, &app, [&instance] { instance.stop(); });
        instance.handle([window](bool toggle) {
            window->setVisible(!toggle || !window->isVisible());
        });
    }

    // `omarchy agent look app` runs the app offscreen with these set, to see
    // the window without a display: size it to OMARCHY_LOOK_SIZE when given,
    // press the keys in OMARCHY_LOOK_KEYS through the window's Shortcuts,
    // save it once it has settled, and quit.
    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()); window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0
                        && shortcut->property("enabled").toBool()
                        && QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS") ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS") : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
