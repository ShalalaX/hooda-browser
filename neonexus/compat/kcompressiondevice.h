#ifndef NEONEXUS_COMPAT_KCOMPRESSIONDEVICE_H
#define NEONEXUS_COMPAT_KCOMPRESSIONDEVICE_H

#include <QBuffer>
#include <QIODevice>
#include <QString>
#include <zlib.h>

class KCompressionDevice : public QIODevice {
    Q_OBJECT
public:
    enum CompressionType { None = 0, GZip = 1, BZip2 = 2, Xz = 3 };

    KCompressionDevice(QIODevice *device, bool autoDeleteInputDevice, CompressionType type = GZip)
        : m_input(device), m_autoDelete(autoDeleteInputDevice), m_type(type) {}
    explicit KCompressionDevice(const QString &, CompressionType type = GZip)
        : m_type(type) {}
    ~KCompressionDevice() override {
        close();
        if (m_autoDelete) delete m_input;
    }

    bool open(OpenMode mode) override {
        if (!m_input) return false;
        if (!m_input->isOpen()) m_input->open(mode);
        m_data.clear();
        m_pos = 0;
        if (m_type == GZip && (mode & ReadOnly)) {
            QByteArray raw = m_input->readAll();
            z_stream zs{};
            if (inflateInit2(&zs, 16 + MAX_WBITS) == Z_OK) {
                zs.next_in = reinterpret_cast<Bytef *>(raw.data());
                zs.avail_in = static_cast<uInt>(raw.size());
                char buf[16384];
                int ret;
                do {
                    zs.next_out = reinterpret_cast<Bytef *>(buf);
                    zs.avail_out = sizeof(buf);
                    ret = inflate(&zs, 0);
                    m_data.append(buf, static_cast<int>(sizeof(buf) - zs.avail_out));
                } while (ret == Z_OK);
                inflateEnd(&zs);
            }
        } else if (m_input && (mode & ReadOnly)) {
            m_data = m_input->readAll();
        }
        return QIODevice::open(mode);
    }

    void close() override { QIODevice::close(); }
    bool isSequential() const override { return false; }
    qint64 size() const override { return m_data.size(); }

    static CompressionType compressionTypeForMimeType(const QString &mime) {
        if (mime.contains(QLatin1String("gzip"))) return GZip;
        return None;
    }

protected:
    qint64 readData(char *data, qint64 maxlen) override {
        qint64 avail = m_data.size() - m_pos;
        if (avail <= 0) return 0;
        qint64 n = qMin(avail, maxlen);
        memcpy(data, m_data.constData() + m_pos, static_cast<size_t>(n));
        m_pos += n;
        return n;
    }
    qint64 writeData(const char *, qint64 len) override { return len; }

private:
    QIODevice *m_input = nullptr;
    bool m_autoDelete = false;
    CompressionType m_type = None;
    QByteArray m_data;
    qint64 m_pos = 0;
};

#endif
