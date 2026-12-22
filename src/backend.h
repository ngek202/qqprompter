#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>

class Backend final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString script READ script NOTIFY scriptChanged)
    Q_PROPERTY(double speed READ speed WRITE setSpeed NOTIFY speedChanged)
    Q_PROPERTY(int readingWidth READ readingWidth WRITE setReadingWidth NOTIFY readingWidthChanged)
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    Q_PROPERTY(bool editing READ editing NOTIFY editingChanged)
    Q_PROPERTY(bool canPlay READ canPlay NOTIFY canPlayChanged)
    Q_PROPERTY(QString saveError READ saveError NOTIFY saveErrorChanged)
    Q_PROPERTY(bool unsaved READ unsaved NOTIFY saveErrorChanged)

public:
    explicit Backend(QString draftPath, QObject *parent = nullptr);
    QString script() const { return m_script; }
    double speed() const { return m_speed; }
    int readingWidth() const { return m_readingWidth; }
    double position() const { return m_position; }
    bool playing() const { return m_playing; }
    bool editing() const { return m_editing; }
    bool canPlay() const { return !m_editing && m_hasText && m_end > 0; }
    QString saveError() const { return m_saveError; }
    bool unsaved() const { return m_unsaved; }

    Q_INVOKABLE void edit();
    Q_INVOKABLE void finishEdit(const QString &text);
    Q_INVOKABLE void setSpeed(double speed);
    Q_INVOKABLE void setReadingWidth(int width);
    Q_INVOKABLE void setEndPosition(double end);
    Q_INVOKABLE void togglePlayback();
    Q_INVOKABLE void restart();
    Q_INVOKABLE void pause() { setPlaying(false); }
    Q_INVOKABLE void advance(double seconds);

signals:
    void scriptChanged();
    void speedChanged();
    void readingWidthChanged();
    void positionChanged();
    void playingChanged();
    void editingChanged();
    void canPlayChanged();
    void saveErrorChanged();

private:
    void setPosition(double position);
    void setPlaying(bool playing);
    void persist();
    void setSaveError(const QString &error, bool unsaved = false);

    QString m_draftPath;
    QByteArray m_diskDraft;
    bool m_draftReadFailed = false;
    QString m_script;
    QString m_saveError;
    double m_speed = 40;
    int m_readingWidth = 300;
    double m_position = 0;
    double m_end = 0;
    bool m_hasText = false;
    bool m_editing = true;
    bool m_playing = false;
    bool m_unsaved = false;
};
