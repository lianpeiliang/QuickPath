#include "store.h"
#include <QtTest>

class StoreTest : public QObject {
    Q_OBJECT
private slots:
    void workflow() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Store store;
        QVERIFY2(store.open(":memory:"),qPrintable(store.error()));
        QString file=dir.filePath(QStringLiteral("中文 文件.txt"));
        QFile target(file);
        QVERIFY(target.open(QIODevice::WriteOnly));
        target.write("original"); target.close();
        QCOMPARE(Store::normalized(dir.filePath("./sub/../中文 文件.txt")),Store::normalized(file));
#ifdef Q_OS_WIN
        QCOMPARE(Store::key(file),Store::key(file.toUpper()));
#else
        QVERIFY(Store::key(file)!=Store::key(file.toUpper()));
#endif
        QVERIFY(store.saveGroup(0,"工作项目"));
        auto groups=store.groups();
        QCOMPARE(groups.size(),1);
        Bookmark b; b.name="文档"; b.path=file; b.group=groups[0].id; b.remark="备注";
        QVERIFY2(store.save(b),qPrintable(store.error()));
        qint64 id=store.duplicate(file);
        QVERIFY(id>0);
        QCOMPARE(store.duplicate(file,id),qint64(0));
        QVERIFY(!store.save(b));
        QVERIFY(store.pin(id,true));
        QVERIFY(store.opened(id));
        auto rows=store.bookmarks();
        QCOMPARE(rows.size(),1);
        QVERIFY(rows[0].pinned);
        QCOMPARE(rows[0].count,qint64(1));
        QVERIFY(rows[0].last>0);
        QVERIFY(store.removeGroup(groups[0].id));
        QCOMPARE(store.bookmarks()[0].group,qint64(0));
        QVERIFY(store.remove({id}));
        QVERIFY(store.bookmarks().isEmpty());
        QVERIFY(target.open(QIODevice::ReadOnly));
        QCOMPARE(target.readAll(),QByteArray("original"));
    }
};
QTEST_GUILESS_MAIN(StoreTest)
#include "test_store.moc"
