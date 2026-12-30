#ifndef NEONEXUS_COMPAT_PHONON_H
#define NEONEXUS_COMPAT_PHONON_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QWidget>

namespace Phonon {
enum State { LoadingState, StoppedState, PlayingState, BufferingState, PausedState, ErrorState };
enum Category { NoCategory = -1, NotificationCategory = 0, MusicCategory = 1, VideoCategory = 2 };
enum ErrorType { NoError = 0, NormalError = 1, FatalError = 2 };

class MediaSource {
public:
    MediaSource() = default;
    MediaSource(const QUrl &url) : m_url(url) {}
    MediaSource(const QString &fileName) : m_url(QUrl::fromLocalFile(fileName)) {}
    QUrl url() const { return m_url; }
private:
    QUrl m_url;
};

class MediaObject : public QObject {
    Q_OBJECT
public:
    explicit MediaObject(QObject *parent = nullptr) : QObject(parent) {}
    State state() const { return StoppedState; }
    ErrorType errorType() const { return NoError; }
    qint64 currentTime() const { return 0; }
    qint64 totalTime() const { return 0; }
    qint64 remainingTime() const { return 0; }
    bool isSeekable() const { return false; }
    bool hasVideo() const { return false; }
    void setCurrentSource(const MediaSource &) {}
    void play() {}
    void pause() {}
    void stop() {}
    void seek(qint64) {}
    void setTickInterval(qint32) {}
Q_SIGNALS:
    void stateChanged(Phonon::State newstate, Phonon::State oldstate);
    void totalTimeChanged(qint64 newTotalTime);
    void finished();
    void bufferStatus(int percentFilled);
    void hasVideoChanged(bool hasVideo);
    void seekableChanged(bool isSeekable);
    void metaDataChanged();
};

class AudioOutput : public QObject {
    Q_OBJECT
public:
    explicit AudioOutput(Category = VideoCategory, QObject *parent = nullptr) : QObject(parent) {}
    qreal volume() const { return 1.0; }
    bool isMuted() const { return false; }
    void setVolume(qreal) {}
    void setMuted(bool) {}
};

class VideoWidget : public QWidget {
    Q_OBJECT
public:
    explicit VideoWidget(QWidget *parent = nullptr) : QWidget(parent) {}
    void enterFullScreen() {}
    void exitFullScreen() {}
    void setFullScreen(bool) {}
};

class VideoPlayer : public QWidget {
    Q_OBJECT
public:
    explicit VideoPlayer(QWidget *parent = nullptr)
        : QWidget(parent), m_media(new MediaObject(this)), m_audio(new AudioOutput(VideoCategory, this)), m_video(new VideoWidget(this)) {}
    explicit VideoPlayer(Category, QWidget *parent = nullptr)
        : QWidget(parent), m_media(new MediaObject(this)), m_audio(new AudioOutput(VideoCategory, this)), m_video(new VideoWidget(this)) {}
    MediaObject *mediaObject() const { return m_media; }
    AudioOutput *audioOutput() const { return m_audio; }
    VideoWidget *videoWidget() const { return m_video; }
    void load(const MediaSource &s) { m_media->setCurrentSource(s); }
    void play() { m_media->play(); }
    void play(const MediaSource &s) { load(s); play(); }
    void play(const QUrl &u) { load(MediaSource(u)); play(); }
    void pause() { m_media->pause(); }
    void stop() { m_media->stop(); }
    void seek(qint64 ms) { m_media->seek(ms); }
    qint64 currentTime() const { return 0; }
    qint64 totalTime() const { return 0; }
    float volume() const { return 1.0f; }
    void setVolume(float) {}
    bool isPlaying() const { return false; }
    bool isPaused() const { return false; }
private:
    MediaObject *m_media;
    AudioOutput *m_audio;
    VideoWidget *m_video;
};

class SeekSlider : public QWidget {
    Q_OBJECT
public:
    explicit SeekSlider(QWidget *parent = nullptr) : QWidget(parent) {}
    explicit SeekSlider(MediaObject *, QWidget *parent = nullptr) : QWidget(parent) {}
    void setMediaObject(MediaObject *) {}
    void setIconVisible(bool) {}
};

inline void createPath(QObject *, QObject *) {}

namespace BackendCapabilities {
inline QStringList availableMimeTypes() { return {}; }
inline bool isMimeTypeAvailable(const QString &) { return false; }
}

} // namespace Phonon

#endif
