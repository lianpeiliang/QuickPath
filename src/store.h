#pragma once
#include <QtCore>
#include <QtSql>

struct Bookmark {
    qint64 id = 0, group = 0, created = 0, last = 0, count = 0;
    QString name, path, remark;
    bool directory = false, pinned = false, exists = false;
};
struct Group { qint64 id; QString name; };

class Store {
public:
    bool open(const QString &file);
    QString error() const { return err; }
    QList<Bookmark> bookmarks();
    QList<Group> groups();
    qint64 duplicate(const QString &path, qint64 except = 0);
    bool save(const Bookmark &b);
    bool remove(const QList<qint64> &ids);
    bool move(const QList<qint64> &ids, qint64 group);
    bool pin(qint64 id, bool pinned);
    bool opened(qint64 id);
    bool saveGroup(qint64 id, const QString &name);
    bool removeGroup(qint64 id);
    static QString normalized(const QString &path);
    static QString key(const QString &path);
private:
    QSqlDatabase db;
    QString err;
    bool run(QSqlQuery &q);
    bool statement(const QString &sql, const QVariantList &args = {});
    bool batch(const QList<qint64> &ids, const QString &sql, const QVariantList &prefix);
};
