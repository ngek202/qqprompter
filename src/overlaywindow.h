#pragma once

#include <QLocalSocket>
#include <QPointF>
#include <QSize>

class QQuickWindow;
namespace LayerShellQt { class Window; }

QPoint clampOrigin(QPoint origin, QSize window, QSize output);

class OverlayWindow final : public QObject {
    Q_OBJECT
public:
    explicit OverlayWindow(QObject *parent = nullptr);
    void attach(QQuickWindow *window);
    Q_INVOKABLE void setEditing(bool editing);
    Q_INVOKABLE void beginDrag(QPointF localPointer);
    Q_INVOKABLE void dragTo();
    Q_INVOKABLE void endDrag();
    Q_INVOKABLE void cancelDrag();

private:
    void place(QPoint origin);
    void requestCursor();
    QQuickWindow *m_window = nullptr;
    LayerShellQt::Window *m_layer = nullptr;
    QLocalSocket m_cursor;
    QByteArray m_response;
    QPoint m_origin;
    QPointF m_grab;
    bool m_dragging = false;
    bool m_finishingDrag = false;
    bool m_pendingMotion = false;
};
