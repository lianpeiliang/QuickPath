#pragma once
#include "store.h"
#include <QtWidgets>

class BookmarkModel : public QAbstractTableModel {
    Q_OBJECT
public:
    QList<Bookmark> rows;
    QHash<qint64,QString> names;
    explicit BookmarkModel(QObject *p=nullptr) : QAbstractTableModel(p) {}
    int rowCount(const QModelIndex &p={}) const override { return p.isValid()?0:rows.size(); }
    int columnCount(const QModelIndex &p={}) const override { return p.isValid()?0:6; }
    QVariant data(const QModelIndex &i,int role) const override;
    QVariant headerData(int s,Qt::Orientation o,int role) const override;
    void replace(QList<Bookmark> b,QHash<qint64,QString> g);
};
class BookmarkProxy : public QSortFilterProxyModel {
    Q_OBJECT
public:
    QString search;
    qint64 view = -1;
    int order = 2;
    explicit BookmarkProxy(QObject *p=nullptr) : QSortFilterProxyModel(p) {}
    void refresh() { invalidate(); sort(0); }
protected:
    bool filterAcceptsRow(int row,const QModelIndex &parent) const override;
    bool lessThan(const QModelIndex &a,const QModelIndex &b) const override;
};
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(Store &store);
protected:
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dropEvent(QDropEvent *e) override;
    void closeEvent(QCloseEvent *e) override;
private:
    Store &store;
    BookmarkModel *model;
    BookmarkProxy *proxy;
    QTableView *table;
    QListWidget *sidebar;
    QLineEdit *search;
    QLabel *status;
    QComboBox *sorter;
    QSettings settings;
    void reload(qint64 select=0);
    void filter();
    Bookmark current() const;
    QList<qint64> selected() const;
    void addPath(const QString &path, bool directory);
    void edit(Bookmark b, bool adding);
    void open(bool parent=false);
    void removeSelected();
    void groupAction(int action);
    void contextMenu(const QPoint &p);
    void report(bool success);
    void moveSelected(qint64 group);
    void copyPath();
};
