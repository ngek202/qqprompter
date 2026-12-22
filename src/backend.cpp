#include "backend.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <cmath>
#include <utility>

Backend::Backend(QString draftPath, QObject *parent) : QObject(parent), m_draftPath(std::move(draftPath)) {
    if (m_draftPath.isEmpty() || !QFileInfo::exists(m_draftPath))
        return;
    QFile file(m_draftPath);
    if (!file.open(QIODevice::ReadOnly)) {
        setSaveError(tr("Could not read the saved draft."));
        return;
    }
    const auto draft = QJsonDocument::fromJson(file.readAll()).object();
    if (!draft.value("script").isString() || !draft.value("speed").isDouble()) {
        setSaveError(tr("Could not read the saved draft."));
        return;
    }
    m_script = draft.value("script").toString();
    m_hasText = !m_script.trimmed().isEmpty();
    m_editing = !m_hasText;
    m_speed = qBound(10.0, draft.value("speed").toDouble(), 160.0);
}

void Backend::edit() {
    if (m_editing)
        return;
    setPlaying(false);
    m_editing = true;
    emit editingChanged();
    emit canPlayChanged();
}

void Backend::finishEdit(const QString &text) {
    if (text != m_script) {
        restart();
        m_script = text;
        m_hasText = !text.trimmed().isEmpty();
        emit scriptChanged();
        persist();
    } else if (!m_saveError.isEmpty() && m_hasText) {
        persist();
    }
    if (m_editing) {
        m_editing = false;
        emit editingChanged();
    }
    emit canPlayChanged();
}

void Backend::setSpeed(double speed) {
    if (!std::isfinite(speed))
        return;
    speed = qBound(10.0, speed, 160.0);
    if (m_speed == speed)
        return;
    m_speed = speed;
    emit speedChanged();
    persist();
}

void Backend::setEndPosition(double end) {
    if (!std::isfinite(end))
        return;
    const bool wasPlayable = canPlay();
    m_end = qMax(0.0, end);
    setPosition(qMin(m_position, m_end));
    if (m_position >= m_end)
        setPlaying(false);
    if (wasPlayable != canPlay())
        emit canPlayChanged();
}

void Backend::togglePlayback() {
    if (!canPlay())
        return;
    if (!m_playing && m_position >= m_end)
        setPosition(0);
    setPlaying(!m_playing);
}

void Backend::restart() {
    setPlaying(false);
    setPosition(0);
}

void Backend::advance(double seconds) {
    if (!m_playing || !std::isfinite(seconds) || seconds <= 0)
        return;
    setPosition(qMin(m_position + seconds * m_speed, m_end));
    if (m_position >= m_end)
        setPlaying(false);
}

void Backend::setPosition(double position) {
    if (position != m_position) {
        m_position = position;
        emit positionChanged();
    }
}

void Backend::setPlaying(bool playing) {
    if (playing != m_playing) {
        m_playing = playing;
        emit playingChanged();
    }
}

void Backend::persist() {
    if (m_draftPath.isEmpty())
        return;
    QSaveFile file(m_draftPath);
    file.setDirectWriteFallback(false);
    const auto bytes = QJsonDocument(QJsonObject{{"script", m_script}, {"speed", m_speed}}).toJson(QJsonDocument::Compact);
    if (!QDir().mkpath(QFileInfo(m_draftPath).absolutePath()) || !file.open(QIODevice::WriteOnly)
        || !file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)
        || file.write(bytes) != bytes.size() || !file.commit()) {
        setSaveError(tr("Could not save the draft."));
        return;
    }
    setSaveError({});
}

void Backend::setSaveError(const QString &error) {
    if (error != m_saveError) {
        m_saveError = error;
        emit saveErrorChanged();
    }
}

void Backend::primaryAction() {
    ++m_count;
    emit countChanged();
}
