#include "store.h"

QString Store::normalized(const QString &path) {
    return QDir::cleanPath(QFileInfo(path).absoluteFilePath());
}
QString Store::key(const QString &path) {
    QString k = normalized(path);
#ifdef Q_OS_WIN
    k = k.toCaseFolded();
#endif
    return k;
}
bool Store::run(QSqlQuery &q) {
    if (q.exec()) return true;
    err = q.lastError().text(); return false;
}
bool Store::statement(const QString &sql, const QVariantList &args) {
    QSqlQuery q(db);
    if (!q.prepare(sql)) { err = q.lastError().text(); return false; }
    for (const auto &a : args) q.addBindValue(a);
    return run(q);
}
bool Store::open(const QString &file) {
    db = QSqlDatabase::addDatabase("QSQLITE");
    db.setDatabaseName(file);
    if (!db.open()) { err = db.lastError().text(); return false; }
    if (!statement("PRAGMA foreign_keys=ON")) return false;
    QSqlQuery v(db);
    if (!v.exec("PRAGMA user_version") || !v.next()) { err = v.lastError().text(); return false; }
    int version = v.value(0).toInt();
    v.finish();
    if (version > 1) { err = "数据库版本高于当前程序支持的版本"; return false; }
    if (version == 1) return true;
    if (!db.transaction()) { err = db.lastError().text(); return false; }
    bool ok = statement("CREATE TABLE groups (id INTEGER PRIMARY KEY, name TEXT NOT NULL UNIQUE, sort_order INTEGER NOT NULL DEFAULT 0, created_at INTEGER NOT NULL)")
        && statement("CREATE TABLE bookmarks (id INTEGER PRIMARY KEY, name TEXT NOT NULL, path TEXT NOT NULL, path_key TEXT NOT NULL UNIQUE, type INTEGER NOT NULL, group_id INTEGER REFERENCES groups(id) ON DELETE SET NULL, remark TEXT NOT NULL DEFAULT '', pinned INTEGER NOT NULL DEFAULT 0, created_at INTEGER NOT NULL, last_opened_at INTEGER, open_count INTEGER NOT NULL DEFAULT 0)")
        && statement("PRAGMA user_version=1");
    if (ok && db.commit()) return true;
    if (ok) err = db.lastError().text();
    db.rollback(); return false;
}
QList<Bookmark> Store::bookmarks() {
    QList<Bookmark> result; QSqlQuery q(db);
    if (!q.exec("SELECT id,name,path,type,group_id,remark,pinned,created_at,last_opened_at,open_count FROM bookmarks")) { err = q.lastError().text(); return result; }
    while (q.next()) {
        Bookmark b; b.id=q.value(0).toLongLong(); b.name=q.value(1).toString(); b.path=q.value(2).toString();
        b.directory=q.value(3).toBool(); b.group=q.value(4).toLongLong(); b.remark=q.value(5).toString();
        b.pinned=q.value(6).toBool(); b.created=q.value(7).toLongLong(); b.last=q.value(8).toLongLong(); b.count=q.value(9).toLongLong();
        result.append(b);
    } return result;
}
QList<Group> Store::groups() {
    QList<Group> result; QSqlQuery q(db);
    if (!q.exec("SELECT id,name FROM groups ORDER BY sort_order,name")) { err=q.lastError().text(); return result; }
    while(q.next()) result.append({q.value(0).toLongLong(),q.value(1).toString()});
    return result;
}
qint64 Store::duplicate(const QString &path, qint64 except) {
    QSqlQuery q(db); q.prepare("SELECT id FROM bookmarks WHERE path_key=? AND id<>?");
    q.addBindValue(key(path)); q.addBindValue(except);
    return run(q) && q.next() ? q.value(0).toLongLong() : 0;
}
bool Store::save(const Bookmark &b) {
    QVariant group = b.group ? QVariant(b.group) : QVariant(QVariant::LongLong);
    QVariantList a = {b.name, normalized(b.path), key(b.path), int(b.directory), group, b.remark};
    if (b.id) { a << b.id; return statement("UPDATE bookmarks SET name=?,path=?,path_key=?,type=?,group_id=?,remark=? WHERE id=?",a); }
    a << QDateTime::currentSecsSinceEpoch();
    return statement("INSERT INTO bookmarks(name,path,path_key,type,group_id,remark,created_at) VALUES(?,?,?,?,?,?,?)",a);
}
bool Store::batch(const QList<qint64> &ids, const QString &sql, const QVariantList &prefix) {
    if (!db.transaction()) { err=db.lastError().text(); return false; }
    for (auto id : ids) { QVariantList a=prefix; a << id; if (!statement(sql,a)) { db.rollback(); return false; } }
    if (db.commit()) return true;
    err=db.lastError().text(); db.rollback(); return false;
}
bool Store::remove(const QList<qint64> &ids) { return batch(ids,"DELETE FROM bookmarks WHERE id=?",{}); }
bool Store::move(const QList<qint64> &ids,qint64 group) { return batch(ids,"UPDATE bookmarks SET group_id=? WHERE id=?",{group ? QVariant(group) : QVariant(QVariant::LongLong)}); }
bool Store::pin(qint64 id,bool pinned) { return statement("UPDATE bookmarks SET pinned=? WHERE id=?",{int(pinned),id}); }
bool Store::opened(qint64 id) { return statement("UPDATE bookmarks SET last_opened_at=?,open_count=open_count+1 WHERE id=?",{QDateTime::currentSecsSinceEpoch(),id}); }
bool Store::saveGroup(qint64 id,const QString &name) {
    if(id) return statement("UPDATE groups SET name=? WHERE id=?",{name,id});
    return statement("INSERT INTO groups(name,created_at) VALUES(?,?)",{name,QDateTime::currentSecsSinceEpoch()});
}
bool Store::removeGroup(qint64 id) { return statement("DELETE FROM groups WHERE id=?",{id}); }
