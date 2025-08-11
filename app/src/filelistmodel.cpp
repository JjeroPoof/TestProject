#include "FileListModel.h"

#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QImage>
#include <QtConcurrent/QtConcurrent>
#include <QMetaObject>
#include <QDebug>
#include <cstring>
#include <GrayScale2BitCodec.h>


//static utils

bool FileListModel::isSupported(const QString& a_ext_lower)
{
    return (a_ext_lower == "bmp" || a_ext_lower == "png" || a_ext_lower == "barch");
}

bool FileListModel::readBarchDims(const QByteArray& a_bytes, int& a_width, int& a_height)
{
    a_width = 0; a_height = 0;
    if (a_bytes.size() < 14) return false;

    const unsigned char* p = reinterpret_cast<const unsigned char*>(a_bytes.constData());
    if (!(p[0] == 'B' && p[1] == '4' && p[2] == 'C' && p[3] == 'H')) return false;

    const quint16 ver = quint16(p[4] | (quint16(p[5]) << 8));
    if (ver != 1) return false;

    const quint32 W = quint32(p[6])  | (quint32(p[7])  << 8) | (quint32(p[8])  << 16) | (quint32(p[9])  << 24);
    const quint32 H = quint32(p[10]) | (quint32(p[11]) << 8) | (quint32(p[12]) << 16) | (quint32(p[13]) << 24);
    if (W == 0 || H == 0) return false;

    a_width = int(W); a_height = int(H);
    return true;
}

//QAbstractItemModel

FileListModel::FileListModel(QObject* parent) : QAbstractListModel(parent) {}

int FileListModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid()) return 0;
    return m_items.size();
}

QVariant FileListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size())
        return {};

    const Item& it = m_items.at(index.row());
    switch (role)
    {
    case NameRole:   return it.name;
    case BytesRole:  return it.bytes;
    case PathRole:   return it.path;
    case ExtRole:    return it.ext;
    case StateRole:  return it.state;
    default:         return {};
    }
}

QHash<int, QByteArray> FileListModel::roleNames() const
{
    return
    {
        { NameRole,  "name"  },
        { BytesRole, "bytes" },
        { PathRole,  "path"  },
        { ExtRole,   "ext"   },
        { StateRole, "state" }
    };
}

QVariantMap FileListModel::get(int row) const
{
    QVariantMap m;
    if (row < 0 || row >= m_items.size()) return m;

    const Item& it = m_items[row];
    m.insert("name",  it.name);
    m.insert("bytes", it.bytes);
    m.insert("path",  it.path);
    m.insert("ext",   it.ext);
    m.insert("state", it.state);
    return m;
}

//QML API

void FileListModel::setDirectory(const QString& path)
{
    setDirectoryInternal(normalizeDir(path));
}

void FileListModel::refresh()
{
    setDirectoryInternal(normalizeDir(m_directory.isEmpty() ? QDir::currentPath() : m_directory));
}

void FileListModel::process(int row)
{
    if (row < 0 || row >= m_items.size()) return;

    Item& it = m_items[row];
    const QString extLower = it.ext.toLower();
    if (!isSupported(extLower))
    {
        const QString msg = QStringLiteral("Невідомий файл: %1").arg(it.name);
        qWarning() << msg;
        emit errorOccurred(msg);
        return;
    }

    setItemState(row, (extLower == "barch") ? QStringLiteral("Розкодовується…")
                                             : QStringLiteral("Кодується…"));

    processAsync(row, it.path, extLower);
}

//directory helpers

QString FileListModel::normalizeDir(const QString& a_path)
{
    QDir dir(a_path);
    return dir.exists() ? dir.absolutePath() : QDir::currentPath();
}

void FileListModel::rebuildFromDir(const QString& a_newDir)
{
    QDir workDir(a_newDir);
    const QFileInfoList list = workDir.entryInfoList(QDir::Files | QDir::Readable, QDir::Name);

    beginResetModel();
    m_items.clear();
    m_items.reserve(list.size());

    for (const QFileInfo& fi : list)
    {
        const QString extLower = fi.suffix().toLower();
        if (!isSupported(extLower)) continue;

        Item item;
        item.name  = fi.fileName();
        item.path  = fi.absoluteFilePath();
        item.ext   = fi.suffix();
        item.bytes = fi.size();
        item.state.clear();
        m_items.push_back(std::move(item));
    }
    endResetModel();
}

void FileListModel::setDirectoryInternal(const QString& a_new_dir)
{
    rebuildFromDir(a_new_dir);

    if (m_directory != a_new_dir)
    {
        m_directory = a_new_dir;
        emit directoryChanged();
    }
}

//state helpers

void FileListModel::setItemState(int a_row, const QString& a_state)
{
    if (a_row < 0 || a_row >= m_items.size()) return;
    m_items[a_row].state = a_state;
    notifyRow(a_row);
}

void FileListModel::notifyRow(int a_row)
{
    if (a_row < 0 || a_row >= m_items.size()) return;
    emit dataChanged(index(a_row, 0), index(a_row, 0), { StateRole });
}

//processing

void FileListModel::processAsync(int a_row, const QString& a_file_path, const QString& a_ext_lower)
{
    QFuture<void> fut = QtConcurrent::run([this, a_row, a_file_path, a_ext_lower]()
    {
        bool ok = true;
        QString err;

        try
        {
            if (a_ext_lower == "barch")
            {
                QByteArray bytes;
                if (!readWholeFile(a_file_path, bytes, err)) { ok = false; }
                else
                {
                    QImage img;
                    if (!decodeBarchToImage(bytes, img, err)) { ok = false; }
                    else if (!saveDecodedBmp(a_file_path, img, err)) { ok = false; }
                }
            }
            else
            {
                QImage img;
                if (!loadGrayImage(a_file_path, img, err)) { ok = false; }
                else
                {
                    std::vector<uint8_t> px;
                    if (!imageToLinearGray(img, px, err)) { ok = false; }
                    else
                    {
                        GrayScale2BitCodec codec;
                        RawImageView raw { img.width(), img.height(), reinterpret_cast<const unsigned char*>(px.data()) };
                        const std::vector<uint8_t> packed = codec.encode(raw);
                        if (!savePackedBarch(a_file_path, packed, err)) { ok = false; }
                    }
                }
            }
        }
        catch (const std::exception& e)
        {
            ok = false;
            err = QString::fromUtf8(e.what());
        }

        handleFinishOnUi(a_row, ok, err);
    });

    Q_UNUSED(fut);
}

void FileListModel::handleFinishOnUi(int a_row, bool a_ok, const QString& a_err)
{
    QMetaObject::invokeMethod(this, [this, a_row, a_ok, a_err]()
    {
        if (!a_err.isEmpty())
            emit errorOccurred(a_err);

        if (a_row >= 0 && a_row < m_items.size())
            setItemState(a_row, a_ok ? QString() : QStringLiteral("Помилка"));
    }, Qt::QueuedConnection);
}

//encode

bool FileListModel::loadGrayImage(const QString& a_file_path, QImage& a_out_img, QString& a_err) const
{
    QImage img(a_file_path);
    if (img.isNull())
    {
        a_err = QStringLiteral("Не вдалося завантажити зображення: %1").arg(a_file_path);
        return false;
    }
    a_out_img = img.convertToFormat(QImage::Format_Grayscale8);
    return true;
}

bool FileListModel::imageToLinearGray(const QImage& a_img, std::vector<uint8_t>& a_out, QString& a_err) const
{
    Q_UNUSED(a_err);
    a_out.resize(size_t(a_img.width()) * size_t(a_img.height()));
    for (int y = 0; y < a_img.height(); ++y)
        std::memcpy(a_out.data() + size_t(y) * size_t(a_img.width()), a_img.constScanLine(y), size_t(a_img.width()));
    return true;
}

bool FileListModel::savePackedBarch(const QString& a_src_path, const std::vector<uint8_t>& a_packed, QString& a_err) const
{
    const QString outName = a_src_path + QStringLiteral(".packed.barch");
    QFile out(outName);
    if (!out.open(QIODevice::WriteOnly))
    {
        a_err = QStringLiteral("Не вдалося створити файл %1").arg(outName);
        return false;
    }

    const qint64 written = out.write(reinterpret_cast<const char*>(a_packed.data()),
                                     qint64(a_packed.size()));
    out.close();

    if (written != qint64(a_packed.size()))
    {
        a_err = QStringLiteral("Помилка запису у файл %1").arg(outName);
        return false;
    }
    return true;
}

//decode

bool FileListModel::readWholeFile(const QString& a_file_path, QByteArray& a_out, QString& a_err) const
{
    QFile f(a_file_path);
    if (!f.open(QIODevice::ReadOnly))
    {
        a_err = QStringLiteral("Не вдалося відкрити файл для читання: %1").arg(a_file_path);
        return false;
    }
    a_out = f.readAll();
    f.close();
    return true;
}

bool FileListModel::decodeBarchToImage(const QByteArray& a_bytes, QImage& a_out_img, QString& a_err) const
{
    int w = 0, h = 0;
    if (!readBarchDims(a_bytes, w, h))
    {
        a_err = QStringLiteral("Некоректний файл BARCH (заголовок)");
        return false;
    }

    GrayScale2BitCodec codec;
    auto view = codec.decode(std::vector<uint8_t>(a_bytes.begin(), a_bytes.end()));

    if (view.width != w || view.height != h || !view.data)
    {
        if (!a_err.isEmpty()) {} // keep style; do nothing
        a_err = QStringLiteral("Невідповідність розмірів пікселів (%1x%2)").arg(w).arg(h);
        if (view.data) delete[] view.data;
        return false;
    }

    QImage img(view.width, view.height, QImage::Format_Grayscale8);
    for (int y = 0; y < view.height; ++y)
        std::memcpy(img.scanLine(y), view.data + size_t(y) * size_t(view.width), size_t(view.width));

    delete[] view.data;
    a_out_img = std::move(img);
    return true;
}

bool FileListModel::saveDecodedBmp(const QString& a_src_path, const QImage& a_img, QString& a_err) const
{
    const QString outName = a_src_path + QStringLiteral(".unpacked.bmp");
    if (!a_img.save(outName, "BMP"))
    {
        a_err = QStringLiteral("Не вдалося зберегти файл %1").arg(outName);
        return false;
    }
    return true;
}

