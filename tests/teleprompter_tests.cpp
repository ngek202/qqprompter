#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "overlaywindow.h"
#include "theme.h"
#include "translator.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count. It walks the code a token at a time, so a string never hides a
// comment or the other way round, C++'s adjacent literals join, and QML's
// single quotes count. A text that isn't a literal can't be in a catalog.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                // The arguments after the text, to the call's closing parenthesis.
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

} // namespace

class TeleprompterTests : public QObject {
    Q_OBJECT

private slots:
    void clampsOverlayOrigin() {
        const QSize window(800, 300), output(1536, 864);
        QCOMPARE(clampOrigin({-20, -9}, window, output), QPoint(0, 0));
        QCOMPARE(clampOrigin({900, 800}, window, output), QPoint(736, 564));
        QCOMPARE(clampOrigin({40, 50}, window, output), QPoint(40, 50));
    }

    void initTestCase() { QQuickStyle::setStyle("Material"); }

    void scrollsAndStopsWithoutJumping() {
        QTemporaryDir dir;
        Backend backend(dir.filePath("draft.json"));
        backend.finishEdit("Read this next.");
        backend.setEndPosition(100);
        backend.togglePlayback();
        backend.advance(0.5);
        QCOMPARE(backend.position(), 20.0);
        backend.setSpeed(80);
        QCOMPARE(backend.position(), 20.0);
        backend.advance(2.0);
        QCOMPARE(backend.position(), 100.0);
        QVERIFY(!backend.playing());
        backend.restart();
        QCOMPARE(backend.position(), 0.0);
        QVERIFY(!backend.playing());
    }

    void editingPausesAndOnlyChangedTextRewinds() {
        QTemporaryDir dir;
        Backend backend(dir.filePath("draft.json"));
        QVERIFY(!backend.canPlay());
        backend.finishEdit(" \n\t");
        backend.setEndPosition(300);
        QVERIFY(!backend.canPlay());
        backend.finishEdit("Hello");
        backend.setEndPosition(0);
        QVERIFY(!backend.canPlay());
        backend.setEndPosition(300);
        backend.togglePlayback();
        backend.advance(0.5);
        backend.edit();
        QVERIFY(backend.editing());
        QVERIFY(!backend.playing());
        backend.finishEdit("Hello");
        QCOMPARE(backend.position(), 20.0);
        backend.edit();
        backend.finishEdit("Goodbye");
        QCOMPARE(backend.position(), 0.0);
    }

    void restoresDraftAndHandlesStorageErrors() {
        QTemporaryDir dir;
        const auto path = dir.filePath("state/draft.json");
        Backend backend(path);
        backend.finishEdit("First line\nSecond line.");
        backend.setSpeed(200);
        QCOMPARE(backend.speed(), 160.0);
        Backend restored(path);
        QCOMPARE(restored.script(), QString("First line\nSecond line."));
        QCOMPARE(restored.speed(), 160.0);
        QVERIFY(!restored.editing());
        QVERIFY(!restored.playing());
        QCOMPARE(restored.position(), 0.0);
        QVERIFY(write(path, "not JSON"));
        Backend corrupt(path);
        QVERIFY(corrupt.editing());
        QVERIFY(!corrupt.saveError().isEmpty());
        QVERIFY(write(dir.filePath("not-directory"), "original"));
        Backend unavailable(dir.filePath("not-directory/draft.json"));
        unavailable.finishEdit("Keep my text");
        QVERIFY(!unavailable.saveError().isEmpty());
        QCOMPARE(unavailable.script(), QString("Keep my text"));
        QFile original(dir.filePath("not-directory"));
        QVERIFY(original.open(QIODevice::ReadOnly));
        QCOMPARE(original.readAll(), QByteArray("original"));
    }

    void readingWidthDefaultsAndPersists() {
        QTemporaryDir dir;
        const auto path = dir.filePath("draft.json");
        QVERIFY(write(path, R"({"script":"Old draft","speed":55})"));
        Backend backend(path);
        QCOMPARE(backend.readingWidth(), 300);
        backend.setReadingWidth(240);
        QCOMPARE(backend.script(), QString("Old draft"));
        QCOMPARE(backend.speed(), 55.0);
        QCOMPARE(Backend(path).readingWidth(), 240);
        backend.setReadingWidth(800);
        QCOMPARE(backend.readingWidth(), 420);
    }

    void staleInstanceDoesNotOverwriteNewerDraft() {
        QTemporaryDir dir;
        const auto path = dir.filePath("draft.json");
        Backend first(path);
        first.finishEdit("Old script");
        Backend second(path);
        first.edit();
        first.finishEdit("New script");
        second.setSpeed(80);
        QVERIFY(second.unsaved());
        QCOMPARE(readCatalog(path).value("script").toString(), QString("New script"));
        QCOMPARE(readCatalog(path).value("speed").toDouble(), 40.0);
    }

    void unreadableDraftIsNotReplaced() {
        QTemporaryDir dir;
        const auto path = dir.filePath("draft.json");
        const QByteArray oldDraft = "{malformed draft";
        QVERIFY(write(path, oldDraft));
        Backend backend(path);
        QVERIFY(!backend.saveError().isEmpty());
        backend.finishEdit("Another draft");
        backend.setSpeed(80);
        QVERIFY(backend.unsaved());
        QFile original(path);
        QVERIFY(original.open(QIODevice::ReadOnly));
        QCOMPARE(original.readAll(), oldDraft);
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void windowEditsAndPlays() {
        // A temp language and theme, so the test never depends on the desktop's.
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        Backend backend(dir.filePath("draft.json"));

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        auto *editor = item(window->contentItem(), "scriptEditor");
        QVERIFY(editor && editor->isVisible());
        auto *widthSlider = item(window->contentItem(), "readingWidthSlider");
        QVERIFY(widthSlider && widthSlider->isVisible());
        widthSlider->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Left);
        QCOMPARE(backend.readingWidth(), 290);
        editor->forceActiveFocus();
        const auto click = [&](const QString &name) {
            auto *button = item(window->contentItem(), name);
            QVERIFY2(button && button->isVisible() && button->isEnabled(), qPrintable(name));
            const auto center = button->mapToScene({button->width() / 2, button->height() / 2});
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, center.toPoint());
        };
        QTest::keyClick(window, Qt::Key_A);
        QTest::keyClick(window, Qt::Key_Return);
        QTest::keyClick(window, Qt::Key_B);
        click("readButton");
        const QString script = "a\nb";
        QTRY_COMPARE(backend.script(), script);
        auto *prompt = item(window->contentItem(), "readingScript");
        QVERIFY(prompt && prompt->isVisible());
        QCOMPARE(prompt->property("text").toString(), script);
        QCOMPARE(prompt->width(), 290.0);
        QCOMPARE(prompt->mapToScene({prompt->width() / 2, 0}).x(), window->width() / 2.0);
        QVERIFY(prompt->mapToScene({0, 0}).y() <= 6);
        auto *viewport = item(window->contentItem(), "readingViewport");
        QVERIFY(viewport && viewport->clip());
        QCOMPARE(viewport->height(), 2 * prompt->property("lineHeight").toDouble());
        auto *close = item(window->contentItem(), "closeButton");
        QVERIFY(close && close->mapToScene({0, 0}).y() >= viewport->height());
        click("speedUp");
        QCOMPARE(backend.speed(), 45.0);
        click("playButton");
        QVERIFY(backend.playing());
        QTRY_VERIFY(backend.position() > 0);
        window->hide();
        QVERIFY(!backend.playing());
        const auto pausedAt = backend.position();
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QCOMPARE(backend.position(), pausedAt);
        QVERIFY(!backend.playing());
        click("editButton");
        QVERIFY(editor->isVisible());
        click("readButton");
        QCOMPARE(backend.position(), pausedAt);
        click("editButton");
        editor->setProperty("text", "New script");
        window->hide();
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QCOMPARE(editor->property("text").toString(), QString("New script"));
        QCOMPARE(backend.script(), script);
        click("readButton");
        QCOMPARE(backend.position(), 0.0);
        QCOMPARE(backend.script(), QString("New script"));

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }
    void launchRetriesDuringClose_data() {
        QTest::addColumn<bool>("sendReady");
        QTest::newRow("closed-before-ready") << false;
        QTest::newRow("closed-after-ready") << true;
    }

    void launchRetriesDuringClose() {
        QFETCH(bool, sendReady);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("qqprompter.sock");
        QLockFile outgoingLock(path + ".lock");
        QVERIFY(outgoingLock.tryLock());
        QLocalServer outgoing;
        QVERIFY(outgoing.listen(path));
        QProcess launched;
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert("QT_QPA_PLATFORM", "offscreen");
        env.insert("XDG_RUNTIME_DIR", dir.path());
        env.insert("XDG_DATA_HOME", dir.path());
        env.remove("OMARCHY_LOOK_SCREENSHOT");
        launched.setProcessEnvironment(env);
        launched.start(QCoreApplication::applicationDirPath() + "/teleprompter", {"--toggle"});
        struct Cleanup {
            QProcess &process;
            ~Cleanup() { if (process.state() != QProcess::NotRunning) { process.kill(); process.waitForFinished(); } }
        } cleanup{launched};
        QVERIFY(outgoing.waitForNewConnection(2000));
        auto *peer = outgoing.nextPendingConnection();
        QVERIFY(peer);
        if (sendReady) {
            QCOMPARE(peer->write("H", 1), 1);
            peer->flush();
            QVERIFY(peer->bytesAvailable() || peer->waitForReadyRead(1000));
            QCOMPARE(peer->read(1), QByteArray("T"));
            QCOMPARE(peer->write("R", 1), 1);
            peer->flush();
        }
        outgoing.close();
        outgoingLock.unlock();
        peer->disconnectFromServer();
        // The successor must take ownership rather than exit after sending to the closer.
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(path + ".lock") || launched.state() == QProcess::NotRunning, 3000);
        QCOMPARE(launched.state(), QProcess::Running);
        QVERIFY(QFile::exists(path + ".lock"));
    }

    void appRoutesConcurrentLaunchesAndRecoversAfterCrash() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert("QT_QPA_PLATFORM", "offscreen");
        env.insert("XDG_RUNTIME_DIR", dir.path());
        env.insert("XDG_DATA_HOME", dir.path());
        env.remove("OMARCHY_LOOK_SCREENSHOT");
        const auto app = QCoreApplication::applicationDirPath() + "/teleprompter";
        struct AppProcess : QProcess {
            ~AppProcess() override {
                if (state() != NotRunning) {
                    kill();
                    waitForFinished();
                }
            }
        } first, second, toggle, restarted, afterRestart;
        const auto launch = [&](QProcess &process, const QStringList &args = {}) {
            process.setProcessEnvironment(env);
            process.start(app, args);
        };
        launch(first);
        launch(second);
        QTRY_VERIFY_WITH_TIMEOUT(first.state() == QProcess::NotRunning
                                 || second.state() == QProcess::NotRunning, 4000);
        auto &primary = first.state() == QProcess::NotRunning ? second : first;
        auto &follower = &primary == &first ? second : first;
        QCOMPARE(primary.state(), QProcess::Running);
        QCOMPARE(follower.exitStatus(), QProcess::NormalExit);
        QCOMPARE(follower.exitCode(), 0);
        launch(toggle, {"--toggle"});
        QVERIFY(toggle.waitForFinished(4000));
        QCOMPARE(toggle.exitStatus(), QProcess::NormalExit);
        QCOMPARE(toggle.exitCode(), 0);
        QCOMPARE(primary.state(), QProcess::Running);
        primary.kill();
        QVERIFY(primary.waitForFinished());
        launch(restarted);
        QVERIFY(restarted.waitForStarted());
        launch(afterRestart, {"--toggle"});
        QTRY_VERIFY_WITH_TIMEOUT(restarted.state() == QProcess::NotRunning
                                 || afterRestart.state() == QProcess::NotRunning, 4000);
        auto &newPrimary = restarted.state() == QProcess::NotRunning ? afterRestart : restarted;
        auto &newFollower = &newPrimary == &restarted ? afterRestart : restarted;
        QCOMPARE(newPrimary.state(), QProcess::Running);
        QCOMPARE(newFollower.exitStatus(), QProcess::NormalExit);
        QCOMPARE(newFollower.exitCode(), 0);
    }
};

QTEST_MAIN(TeleprompterTests)
#include "teleprompter_tests.moc"
