#include "backend.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>
#include <cmath>
#include <utility>

Backend::Backend(QString draftPath, QObject *parent) : QObject(parent), m_draftPath(std::move(draftPath)) {
    if (m_draftPath.isEmpty() || !QFileInfo::exists(m_draftPath))
        return;
    QFile file(m_draftPath);
    const bool opened = file.open(QIODevice::ReadOnly);
    if (opened)
        m_diskDraft = file.readAll();
    const auto draft = QJsonDocument::fromJson(m_diskDraft).object();
    if (!opened || file.error() != QFileDevice::NoError
        || !draft.value("script").isString() || !draft.value("speed").isDouble()) {
        m_draftReadFailed = true;
        setSaveError(tr("Could not read the saved draft."));
        return;
    }
    m_script = draft.value("script").toString();
    m_hasText = !m_script.trimmed().isEmpty();
    m_editing = !m_hasText;
    m_speed = qBound(10.0, draft.value("speed").toDouble(), 160.0);
    m_readingWidth = qBound(220, draft.value("readingWidth").toInt(300), 420);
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
    } else if (m_unsaved) {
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

void Backend::setReadingWidth(int width) {
    width = qBound(220, width, 420);
    if (m_readingWidth == width)
        return;
    m_readingWidth = width;
    emit readingWidthChanged();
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
    if (m_draftReadFailed) {
        setSaveError(tr("The original draft could not be read and was not replaced."), true);
        return;
    }
    QLockFile lock(m_draftPath + ".lock");
    if (!QDir().mkpath(QFileInfo(m_draftPath).absolutePath()) || !lock.tryLock(0)) {
        setSaveError(tr("Could not save the draft."), true);
        return;
    }
    // Hold the lock from comparison to commit so two open prompts cannot
    // overwrite each other's script or speed with a stale snapshot.
    QFile current(m_draftPath);
    const bool exists = current.exists();
    if (exists != !m_diskDraft.isNull()
        || (exists && (!current.open(QIODevice::ReadOnly) || current.readAll() != m_diskDraft
                       || current.error() != QFileDevice::NoError))) {
        setSaveError(tr("The saved draft changed elsewhere. Your changes were not saved."), true);
        return;
    }
    current.close();
    QSaveFile file(m_draftPath);
    file.setDirectWriteFallback(false);
    const auto bytes = QJsonDocument(QJsonObject{{"script", m_script}, {"speed", m_speed},
                                               {"readingWidth", m_readingWidth}}).toJson(QJsonDocument::Compact);
    if (!file.open(QIODevice::WriteOnly) || !file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)
        || file.write(bytes) != bytes.size() || !file.commit()) {
        setSaveError(tr("Could not save the draft."), true);
        return;
    }
    m_diskDraft = bytes;
    setSaveError({});
}

void Backend::setSaveError(const QString &error, bool unsaved) {
    if (error != m_saveError || unsaved != m_unsaved) {
        m_saveError = error;
        m_unsaved = unsaved;
        emit saveErrorChanged();
    }
}
