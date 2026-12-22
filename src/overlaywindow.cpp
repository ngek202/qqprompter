#include "overlaywindow.h"

#include <LayerShellQt/Window>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickWindow>
#include <QScreen>

QPoint clampOrigin(QPoint origin, QSize window, QSize output) {
    return {qBound(0, origin.x(), qMax(0, output.width() - window.width())),
            qBound(0, origin.y(), qMax(0, output.height() - window.height()))};
}

OverlayWindow::OverlayWindow(QObject *parent) : QObject(parent) {
    connect(&m_cursor, &QLocalSocket::connected, this, [this] { m_cursor.write("j/cursorpos"); });
    connect(&m_cursor, &QLocalSocket::readyRead, this, [this] { m_response += m_cursor.readAll(); });
    connect(&m_cursor, &QLocalSocket::disconnected, this, [this] {
        m_response += m_cursor.readAll();
        const auto pos = QJsonDocument::fromJson(m_response).object();
        if ((m_dragging || m_finishingDrag) && pos.value("x").isDouble()
            && pos.value("y").isDouble() && m_window->screen()) {
            const QPointF cursor(pos.value("x").toDouble(), pos.value("y").toDouble());
            place((cursor - m_window->screen()->geometry().topLeft() - m_grab).toPoint());
        }
        m_finishingDrag = false;
        if (m_dragging && m_pendingMotion)
            requestCursor();
    });
}

void OverlayWindow::attach(QQuickWindow *window) {
    m_window = window;
    if (!QGuiApplication::platformName().startsWith("wayland"))
        return;
    m_layer = LayerShellQt::Window::get(window);
    m_layer->setScope("teleprompter");
    m_layer->setLayer(LayerShellQt::Window::LayerOverlay);
    m_layer->setAnchors(LayerShellQt::Window::Anchors{LayerShellQt::Window::AnchorTop,
                                                     LayerShellQt::Window::AnchorLeft});
    m_layer->setExclusiveZone(-1);
    m_layer->setActivateOnShow(false);
    setEditing(false);
    if (auto *screen = window->screen()) {
        m_layer->setScreen(screen);
        place({(screen->size().width() - window->width()) / 2, 0});
        connect(screen, &QScreen::geometryChanged, this, [this] { place(m_origin); });
    }
    const auto resized = [this] {
        m_layer->setDesiredSize(m_window->size());
        place(m_origin);
    };
    connect(window, &QWindow::widthChanged, this, resized);
    connect(window, &QWindow::heightChanged, this, resized);
    resized();
}

void OverlayWindow::setEditing(bool editing) {
    if (m_layer) {
        m_layer->setKeyboardInteractivity(editing ? LayerShellQt::Window::KeyboardInteractivityOnDemand
                                                  : LayerShellQt::Window::KeyboardInteractivityNone);
        m_window->update();
    }
}

void OverlayWindow::place(QPoint origin) {
    if (!m_layer || !m_window->screen())
        return;
    m_origin = clampOrigin(origin, m_window->size(), m_window->screen()->size());
    m_layer->setMargins({m_origin.x(), m_origin.y(), 0, 0});
    // A layer-shell margin takes effect on the next surface commit.
    m_window->update();
}

void OverlayWindow::beginDrag(QPointF localPointer) {
    cancelDrag();
    m_grab = localPointer;
    m_dragging = m_layer != nullptr;
}

void OverlayWindow::dragTo() {
    if (!m_dragging)
        return;
    m_pendingMotion = true;
    if (m_cursor.state() == QLocalSocket::UnconnectedState)
        requestCursor();
}

void OverlayWindow::endDrag() {
    m_dragging = false;
    if (m_pendingMotion) {
        // Replace an older in-flight query with the latest pointer position.
        cancelDrag();
        m_finishingDrag = true;
        requestCursor();
    } else {
        m_finishingDrag = m_cursor.state() != QLocalSocket::UnconnectedState;
    }
}

void OverlayWindow::cancelDrag() {
    m_dragging = false;
    m_finishingDrag = false;
    m_pendingMotion = false;
    m_cursor.abort();
}

void OverlayWindow::requestCursor() {
    // Layer-shell has no global surface coordinates or move request. Read the
    // compositor's logical pointer position on motion, never on an idle timer.
    const auto runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    const auto instance = qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE");
    m_response.clear();
    m_pendingMotion = false;
    m_cursor.connectToServer(runtime + "/hypr/" + instance + "/.socket.sock");
}
