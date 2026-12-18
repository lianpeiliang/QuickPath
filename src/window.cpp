#include "window.h"

static QString dateText(qint64 t) {
    return t ? QDateTime::fromSecsSinceEpoch(t).toString("yyyy-MM-dd HH:mm") : "未访问";
}
QVariant BookmarkModel::data(const QModelIndex &i,int role) const {
    if (!i.isValid() || i.row()>=rows.size()) return {};
    const auto &b=rows[i.row()];
    if(role==Qt::ToolTipRole) return b.path+(b.remark.isEmpty()?"":"\n"+b.remark);
    if(role==Qt::ForegroundRole && !b.exists) return QColor("#a05b26");
    if(role==Qt::DecorationRole && i.column()==0) {
        static QFileIconProvider icons;
        return icons.icon(b.directory?QFileIconProvider::Folder:QFileIconProvider::File);
    }
    if(role!=Qt::DisplayRole) return {};
    switch(i.column()) {
    case 0: return (b.pinned?QStringLiteral("★ "):QString())+b.name+(!b.exists?QStringLiteral(" [不可访问]"):QString());
    case 1: return QDir::toNativeSeparators(b.path);
    case 2: return names.value(b.group,"未分组");
    case 3: return dateText(b.last);
    case 4: return b.count;
    case 5: return dateText(b.created);
    } return {};
}
QVariant BookmarkModel::headerData(int s,Qt::Orientation o,int role) const {
    if(o!=Qt::Horizontal || role!=Qt::DisplayRole) return {};
    static const QStringList labels={"名称","路径","分组","最近访问","次数","添加时间"};
    return labels.value(s);
}
void BookmarkModel::replace(QList<Bookmark> b,QHash<qint64,QString> g) {
    beginResetModel(); rows=std::move(b); names=std::move(g); endResetModel();
}
bool BookmarkProxy::filterAcceptsRow(int row,const QModelIndex &) const {
    auto m=static_cast<BookmarkModel*>(sourceModel());
    const auto &b=m->rows[row];
    if(view==-2 && !b.pinned) return false;
    if(view==-3 && !b.last) return false;
    if(view>=0 && b.group!=view) return false;
    return search.isEmpty() || b.name.contains(search,Qt::CaseInsensitive)
        || b.path.contains(search,Qt::CaseInsensitive) || b.remark.contains(search,Qt::CaseInsensitive);
}
bool BookmarkProxy::lessThan(const QModelIndex &a,const QModelIndex &b) const {
    auto m=static_cast<BookmarkModel*>(sourceModel());
    const auto &x=m->rows[a.row()], &y=m->rows[b.row()];
    if(view!=-3 && x.pinned!=y.pinned) return x.pinned;
    int mode=view==-3?2:order;
    if(mode==0) {
        int c=QString::localeAwareCompare(x.name.toCaseFolded(),y.name.toCaseFolded());
        if(c) return c<0;
    }
    if(mode==1 && x.created!=y.created) return x.created>y.created;
    if(mode==2 && x.last!=y.last) return x.last>y.last;
    if(mode==3 && x.count!=y.count) return x.count>y.count;
    if(x.created!=y.created) return x.created>y.created;
    return x.id<y.id;
}

MainWindow::MainWindow(Store &s) : store(s) {
    setWindowTitle("QuickPath · 路径收藏");
    setAcceptDrops(true);
    auto central=new QWidget; auto layout=new QVBoxLayout(central);
    auto top=new QHBoxLayout;
    search=new QLineEdit; search->setPlaceholderText("搜索名称、路径或备注…"); search->setClearButtonEnabled(true);
    QPushButton *file=new QPushButton("添加文件"), *dir=new QPushButton("添加目录"), *manual=new QPushButton("粘贴路径");
    top->addWidget(search,1); top->addWidget(file); top->addWidget(dir); top->addWidget(manual); layout->addLayout(top);
    auto split=new QSplitter;
    auto side=new QWidget; auto sl=new QVBoxLayout(side); sl->setContentsMargins(0,0,0,0);
    sidebar=new QListWidget; sidebar->setContextMenuPolicy(Qt::CustomContextMenu);
    sl->addWidget(sidebar); auto newGroup=new QPushButton("+ 新建分组"); sl->addWidget(newGroup);
    split->addWidget(side);
    table=new QTableView; model=new BookmarkModel(this); proxy=new BookmarkProxy(this);
    proxy->setSourceModel(model); table->setModel(proxy);
    table->setSelectionBehavior(QAbstractItemView::SelectRows); table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers); table->setContextMenuPolicy(Qt::CustomContextMenu);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    table->horizontalHeader()->setStretchLastSection(true);
    for(int i=0;i<5;++i) table->setColumnWidth(i,QList<int>{190,320,110,145,65}[i]);
    table->setWordWrap(false); table->setTextElideMode(Qt::ElideMiddle);
    split->addWidget(table); split->setStretchFactor(1,1); split->setSizes({170,760}); layout->addWidget(split,1);
    auto bottom=new QHBoxLayout; status=new QLabel; sorter=new QComboBox;
    sorter->addItems({"名称","添加时间","最近访问","访问次数"});
    bottom->addWidget(status,1); bottom->addWidget(new QLabel("排序")); bottom->addWidget(sorter); layout->addLayout(bottom);
    setCentralWidget(central);
    connect(file,&QPushButton::clicked,this,[this]{ auto p=QFileDialog::getOpenFileName(this,"添加文件"); if(!p.isEmpty()) addPath(p,false); });
    connect(dir,&QPushButton::clicked,this,[this]{ auto p=QFileDialog::getExistingDirectory(this,"添加目录"); if(!p.isEmpty()) addPath(p,true); });
    connect(manual,&QPushButton::clicked,this,[this]{
        bool ok=false; auto p=QInputDialog::getText(this,"添加路径","输入文件或目录的绝对路径",QLineEdit::Normal,{},&ok).trimmed();
        if(ok && !p.isEmpty()) {
            if(!QFileInfo(p).isAbsolute()) { QMessageBox::warning(this,"路径","请输入绝对路径"); return; }
            addPath(p,QFileInfo(p).isDir());
        }
    });
    connect(newGroup,&QPushButton::clicked,this,[this]{groupAction(0);});
    connect(sidebar,&QListWidget::currentItemChanged,this,[this](QListWidgetItem *item){ if(item) { proxy->view=item->data(Qt::UserRole).toLongLong(); filter(); } });
    connect(sidebar,&QWidget::customContextMenuRequested,this,[this](const QPoint &p){
        auto item=sidebar->itemAt(p); if(!item || item->data(Qt::UserRole).toLongLong()<=0) return;
        sidebar->setCurrentItem(item); QMenu m; auto rename=m.addAction("重命名"); auto del=m.addAction("删除分组");
        auto a=m.exec(sidebar->viewport()->mapToGlobal(p)); if(a==rename) groupAction(1); if(a==del) groupAction(2);
    });
    connect(search,&QLineEdit::textChanged,this,[this](const QString &t){proxy->search=t; filter();});
    connect(sorter,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this](int i){proxy->order=i; filter();});
    connect(table,&QTableView::doubleClicked,this,[this]{open();});
    connect(table,&QWidget::customContextMenuRequested,this,&MainWindow::contextMenu);
    auto shortcut=[this](const QKeySequence &key, QWidget *scope, std::function<void()> fn) {
        auto s=new QShortcut(key,scope); s->setContext(scope==this?Qt::WindowShortcut:Qt::WidgetShortcut);
        connect(s,&QShortcut::activated,this,fn);
    };
    shortcut(QKeySequence("Ctrl+F"),this,[this]{search->setFocus(); search->selectAll();});
    shortcut(QKeySequence("Escape"),search,[this]{search->clear();});
    shortcut(QKeySequence("Ctrl+C"),table,[this]{copyPath();});
    shortcut(QKeySequence("Return"),table,[this]{open();});
    shortcut(QKeySequence("Enter"),table,[this]{open();});
    shortcut(QKeySequence("Delete"),table,[this]{removeSelected();});
    shortcut(QKeySequence("F2"),table,[this]{auto b=current(); if(b.id) edit(b,false);});
    shortcut(QKeySequence("F5"),this,[this]{reload();});
    resize(1020,620);
    restoreGeometry(settings.value("geometry").toByteArray());
    sorter->setCurrentIndex(settings.value("sort",2).toInt()); proxy->order=sorter->currentIndex();
    proxy->view=settings.value("view",-1).toLongLong();
    reload();
}
void MainWindow::filter() {
    proxy->refresh();
    status->setText(QString("共 %1 项 | 当前显示 %2 项%3").arg(model->rowCount()).arg(proxy->rowCount())
        .arg(proxy->rowCount()?QString():QStringLiteral(" · 添加文件或目录，或将目标拖拽至此")));
}
void MainWindow::reload(qint64 select) {
    auto groups=store.groups(); QHash<qint64,QString> names;
    for(const auto &g:groups) names[g.id]=g.name;
    auto rows=store.bookmarks();
    for(auto &b:rows) {
        QFileInfo info(b.path);
        b.exists=info.exists() && info.isReadable();
    }
    model->replace(rows,names);
    qint64 view=proxy->view;
    if(view>0 && !names.contains(view)) view=-1;
    {
        QSignalBlocker block(sidebar);
        sidebar->clear();
        auto item=[this](const QString &name,qint64 id) {
            auto it=new QListWidgetItem(name,sidebar); it->setData(Qt::UserRole,id); return it;
        };
        item("全部收藏",-1); item("置顶收藏",-2); item("最近访问",-3); item("未分组",0);
        auto heading=item("我的分组",-4); heading->setFlags(Qt::NoItemFlags);
        for(const auto &g:groups) item(g.name,g.id);
        for(int i=0;i<sidebar->count();++i)
            if(sidebar->item(i)->data(Qt::UserRole).toLongLong()==view) sidebar->setCurrentRow(i);
    }
    proxy->view=view; filter();
    if(select) for(int i=0;i<proxy->rowCount();++i) {
        auto idx=proxy->index(i,0);
        if(model->rows[proxy->mapToSource(idx).row()].id==select) {
            table->selectRow(i); table->scrollTo(idx); break;
        }
    }
}
Bookmark MainWindow::current() const {
    auto idx=proxy->mapToSource(table->currentIndex());
    return idx.isValid()?model->rows.value(idx.row()):Bookmark{};
}
QList<qint64> MainWindow::selected() const {
    QList<qint64> ids;
    for(auto idx:table->selectionModel()->selectedRows()) ids << model->rows[proxy->mapToSource(idx).row()].id;
    return ids;
}
void MainWindow::report(bool success) {
    if(!success) QMessageBox::critical(this,"保存失败",store.error());
}
void MainWindow::addPath(const QString &path,bool directory) {
    Bookmark b; b.path=Store::normalized(path); b.directory=directory;
    if(proxy->view>0) b.group=proxy->view;
    QString clean=b.path; while(clean.size()>1 && clean.endsWith('/')) clean.chop(1);
    b.name=QFileInfo(clean).fileName(); if(b.name.isEmpty()) b.name=clean;
    auto dup=store.duplicate(b.path);
    if(dup) {
        proxy->view=-1; search->clear(); reload(dup);
        QMessageBox::information(this,"重复收藏","该路径已收藏。"); return;
    }
    edit(b,true);
}
void MainWindow::edit(Bookmark b,bool adding) {
    QDialog dialog(this); dialog.setWindowTitle(adding?"添加收藏":"编辑收藏");
    auto layout=new QVBoxLayout(&dialog); auto form=new QFormLayout;
    QLineEdit *name=new QLineEdit(b.name), *path=new QLineEdit(QDir::toNativeSeparators(b.path));
    auto remark=new QTextEdit(b.remark); remark->setMaximumHeight(90);
    auto group=new QComboBox; group->addItem("未分组",qint64(0));
    for(auto g:store.groups()) group->addItem(g.name,g.id);
    group->setCurrentIndex(qMax(0,group->findData(b.group)));
    auto type=new QComboBox; type->addItems({"文件","目录"}); type->setCurrentIndex(b.directory?1:0);
    form->addRow("名称",name); form->addRow("绝对路径",path); form->addRow("类型",type);
    form->addRow("分组",group); form->addRow("备注",remark); layout->addLayout(form);
    auto buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Save)->setText("保存"); buttons->button(QDialogButtonBox::Cancel)->setText("取消");
    layout->addWidget(buttons); dialog.resize(480,310);
    connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
        if(name->text().trimmed().isEmpty() || !QFileInfo(path->text().trimmed()).isAbsolute()) {
            QMessageBox::warning(&dialog,"输入有误","请填写名称和绝对路径。"); return;
        }
        QString p=Store::normalized(path->text().trimmed());
        auto dup=store.duplicate(p,b.id);
        if(dup) {
            QMessageBox::information(&dialog,"重复收藏","该路径已收藏。");
            dialog.done(2); b.id=dup; return;
        }
        QFileInfo info(p);
        if(!info.exists() || !info.isReadable()) {
            if(QMessageBox::question(&dialog,"路径不可访问","路径不存在或不可访问，仍要保存吗？",
                QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
        } else if(info.isDir()!=(type->currentIndex()==1)) {
            QMessageBox::warning(&dialog,"类型不匹配","请选择与实际路径一致的类型。"); return;
        }
        b.name=name->text().trimmed(); b.path=p; b.directory=type->currentIndex()==1;
        b.group=group->currentData().toLongLong(); b.remark=remark->toPlainText();
        if(!store.save(b)) { report(false); return; }
        dialog.accept();
    });
    int result=dialog.exec();
    if(result==2) { search->clear(); proxy->view=-1; reload(b.id); }
    else if(result==QDialog::Accepted) { search->clear(); proxy->view=-1; reload(adding?store.duplicate(b.path):b.id); }
}
void MainWindow::open(bool parent) {
    auto b=current(); if(!b.id) return;
    QFileInfo info(b.path);
    if(!info.exists() || !info.isReadable()) {
        QMessageBox::warning(this,"无法打开","路径不存在或不可访问。"); reload(b.id); return;
    }
    QString target=parent && !b.directory?info.absolutePath():b.path;
    if(!QDesktopServices::openUrl(QUrl::fromLocalFile(target))) {
        QMessageBox::warning(this,"打开失败","系统未接受打开请求。"); return;
    }
    if(!parent) report(store.opened(b.id));
    reload(b.id);
}
void MainWindow::copyPath() {
    auto b=current(); if(b.id) QApplication::clipboard()->setText(QDir::toNativeSeparators(b.path));
}
void MainWindow::removeSelected() {
    auto ids=selected(); if(ids.isEmpty()) return;
    if(QMessageBox::question(this,"删除收藏",QString("删除选中的 %1 条收藏？实际文件不会被删除。").arg(ids.size()),
       QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
    report(store.remove(ids)); reload();
}
void MainWindow::moveSelected(qint64 group) {
    auto ids=selected(); if(ids.isEmpty()) return;
    report(store.move(ids,group)); reload();
}
void MainWindow::contextMenu(const QPoint &p) {
    auto idx=table->indexAt(p); if(!idx.isValid()) return;
    if(!table->selectionModel()->isRowSelected(idx.row(),QModelIndex())) table->selectRow(idx.row());
    table->setCurrentIndex(idx);
    auto b=current(); if(!b.id) return;
    QMenu menu;
    QAction *a=menu.addAction("打开"), *parent=menu.addAction("打开所在目录"), *copy=menu.addAction("复制路径");
    auto pin=menu.addAction(b.pinned?"取消置顶":"置顶");
    auto editAction=menu.addAction("编辑"); auto move=menu.addMenu("移动到分组");
    QHash<QAction*,qint64> targets; targets[move->addAction("未分组")]=0;
    for(auto g:store.groups()) targets[move->addAction(g.name)]=g.id;
    auto del=menu.addAction("删除收藏"); auto action=menu.exec(table->viewport()->mapToGlobal(p));
    if(action==a) open(); else if(action==parent) open(true); else if(action==copy) copyPath();
    else if(action==pin) { report(store.pin(b.id,!b.pinned)); reload(b.id); }
    else if(action==editAction) edit(b,false); else if(action==del) removeSelected();
    else if(targets.contains(action)) moveSelected(targets.value(action));
}
void MainWindow::groupAction(int action) {
    auto item=sidebar->currentItem(); qint64 id=item?item->data(Qt::UserRole).toLongLong():0;
    if(action==0) id=0;
    if(action && id<=0) return;
    if(action==2) {
        if(QMessageBox::question(this,"删除分组","删除此分组？收藏将移至未分组。",
           QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes) {
            report(store.removeGroup(id)); reload();
        } return;
    }
    bool ok=false; QString name=QInputDialog::getText(this,id?"重命名分组":"新建分组","分组名称",
        QLineEdit::Normal,id?item->text():QString(),&ok).trimmed();
    if(!ok || name.isEmpty()) return;
    if(name=="未分组" || name=="全部收藏" || name=="置顶收藏" || name=="最近访问" || name=="我的分组") {
        QMessageBox::warning(this,"分组名称","该名称为系统视图名称。"); return;
    }
    report(store.saveGroup(id,name)); reload();
}
void MainWindow::dragEnterEvent(QDragEnterEvent *e) {
    if(e->mimeData()->hasUrls()) e->acceptProposedAction();
}
void MainWindow::dropEvent(QDropEvent *e) {
    if(!e->mimeData()->hasUrls()) return;
    e->acceptProposedAction();
    for(const auto &url:e->mimeData()->urls()) if(url.isLocalFile()) {
        auto p=url.toLocalFile(); addPath(p,QFileInfo(p).isDir());
    }
}
void MainWindow::closeEvent(QCloseEvent *e) {
    settings.setValue("geometry",saveGeometry()); settings.setValue("sort",sorter->currentIndex());
    settings.setValue("view",proxy->view); QMainWindow::closeEvent(e);
}
