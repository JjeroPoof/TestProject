#ifndef FILELISTMODEL_H
#define FILELISTMODEL_H

#include <QAbstractListModel>
#include <QVector>
#include <QString>

class FileListModel final : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString directory READ directory NOTIFY directoryChanged)

public:
    explicit FileListModel(QObject* parent = nullptr);

    enum FileRoles
    {
        NameRole  = Qt::UserRole + 1,
        BytesRole,
        PathRole,
        ExtRole,
        StateRole
    };
    Q_ENUM(FileRoles)

    //QAbstractItemModel
    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    //QML API
    Q_INVOKABLE void setDirectory(const QString& path);
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void process(int row);
    Q_INVOKABLE QVariantMap get(int row) const;

    QString directory() const { return m_directory; }

Q_SIGNALS:
    void errorOccurred(const QString& a_message);
    void directoryChanged();

private:
    struct Item
    {
        QString name;
        QString path;
        QString ext;
        qint64  bytes = 0;
        QString state;
    };

    //static utils
    static bool isSupported(const QString& a_ext_lower);
    static bool readBarchDims(const QByteArray& a_bytes, int& a_width, int& a_height);

    //directory helpers
    static QString normalizeDir(const QString& a_path);
    void rebuildFromDir(const QString& a_newDir);
    void setDirectoryInternal(const QString& a_new_dir);

    //state helpers
    void setItemState(int a_row, const QString& a_state);
    void notifyRow(int a_row);

    //processing
    void processAsync(int a_row, const QString& a_file_path, const QString& a_ext_lower);
    void handleFinishOnUi(int a_row, bool a_ok, const QString& a_err);

    //encode (bmp/png -> barch)
    bool loadGrayImage(const QString& a_file_path, QImage& a_out_img, QString& a_err) const;
    bool imageToLinearGray(const QImage& a_img, std::vector<uint8_t>& a_out, QString& a_err) const;
    bool savePackedBarch(const QString& a_src_path, const std::vector<uint8_t>& a_packed, QString& a_err) const;

    //decode (barch -> bmp)
    bool readWholeFile(const QString& a_file_path, QByteArray& a_out, QString& a_err) const;
    bool decodeBarchToImage(const QByteArray& a_bytes, QImage& a_out_img, QString& a_err) const;
    bool saveDecodedBmp(const QString& a_src_path, const QImage& a_img, QString& a_err) const;

private:
    QVector<Item> m_items;
    QString m_directory;
};

#endif // FILELISTMODEL_H
