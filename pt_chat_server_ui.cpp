// pt_chat_server_ui.cpp
#include <QtCore>
#include <QtNetwork>
#include <QtWidgets>

// ---------------- Core ----------------
struct Client {
    QTcpSocket* sock = nullptr;
    QString id, role;     // "user" | "pt"
    QByteArray buf;
    Client* partner = nullptr;
};

class ServerCore : public QObject {
    Q_OBJECT
public:
    explicit ServerCore(QObject* parent=nullptr) : QObject(parent) {
        connect(&tcp, &QTcpServer::newConnection, this, &ServerCore::onNew);
    }
    bool listen(quint16 port) {
        if (tcp.isListening()) tcp.close();
        const bool ok = tcp.listen(QHostAddress::Any, port);
        if (!ok) emit logMsg(QString("listen failed: %1").arg(tcp.errorString()));
        else     emit logMsg(QString("[PT-CHAT] listen on %1").arg(port));
        return ok;
    }
    void close() {
        for (auto s : bySock.keys()) { s->disconnectFromHost(); s->deleteLater(); }
        qDeleteAll(bySock); bySock.clear(); byId.clear();
        tcp.close();
        emit listsChanged(users(), pts(), pairs());
    }
    bool isListening() const { return tcp.isListening(); }

    bool forcePair(const QString& a, const QString& b) {
        Client* ca = byId.value(a,nullptr); Client* cb = byId.value(b,nullptr);
        if(!ca || !cb || ca==cb) return false;
        breakPair(ca); breakPair(cb);
        ca->partner = cb; cb->partner = ca;
        notify(ca,"set_partner",{{"ok",true},{"with",cb->id}});
        notify(cb,"paired",     {{"with",ca->id}});
        emit logMsg(QString("[pair] %1 <-> %2").arg(a,b));
        emit listsChanged(users(), pts(), pairs());
        return true;
    }
    bool forceUnpair(const QString& a) {
        Client* ca = byId.value(a,nullptr); if(!ca) return false;
        if(!ca->partner) return true;
        Client* cb = ca->partner; ca->partner=nullptr; if(cb->partner==ca) cb->partner=nullptr;
        notify(ca,"unpaired",{{"with",cb->id}});
        notify(cb,"unpaired",{{"with",ca->id}});
        emit logMsg(QString("[unpair] %1 x %2").arg(a,cb->id));
        emit listsChanged(users(), pts(), pairs());
        return true;
    }

    QStringList users() const { QStringList r; for (auto c : byId) if (c->role=="user") r<<c->id; r.sort(); return r; }
    QStringList pts()   const { QStringList r; for (auto c : byId) if (c->role=="pt")   r<<c->id; r.sort(); return r; }
    QList<QPair<QString,QString>> pairs() const {
        QList<QPair<QString,QString>> r; QSet<QString> seen;
        for (auto c : byId) {
            if (!c->partner) continue;
            const QString a=c->id, b=c->partner->id;
            const QString key = (a<b)? a+"|"+b : b+"|"+a;
            if (seen.contains(key)) continue; seen.insert(key);
            if (a<b) r.push_back({a,b}); else r.push_back({b,a});
        }
        std::sort(r.begin(), r.end(), [](auto& x, auto& y){ return x.first<y.first; });
        return r;
    }

signals:
    void logMsg(const QString& s);
    void listsChanged(const QStringList& users, const QStringList& pts,
                      const QList<QPair<QString,QString>>& pairs);

private:
    QTcpServer tcp;
    QHash<QTcpSocket*, Client*> bySock;
    QHash<QString, Client*>     byId;

    static QByteArray line(const QJsonObject& o){ QByteArray b = QJsonDocument(o).toJson(QJsonDocument::Compact); b.append('\n'); return b; }
    static QJsonObject err(const QString& code, const QString& msg = {}){
        QJsonObject o{{"type","error"},{"code",code}}; if(!msg.isEmpty()) o["msg"]=msg; return o;
    }
    void send(QTcpSocket* s, const QJsonObject& o){ if(s) s->write(line(o)); }
    void notify(Client* c, const QString& t, const QJsonObject& extra = {}){
        if(!c||!c->sock) return; QJsonObject o{{"type",t}}; for(auto it=extra.begin(); it!=extra.end(); ++it) o[it.key()]=it.value(); send(c->sock,o);
    }
    void breakPair(Client* c){
        if(!c || !c->partner) return; Client* p=c->partner; c->partner=nullptr; if(p->partner==c) p->partner=nullptr;
        notify(c,"unpaired",{{"with",p->id}}); notify(p,"unpaired",{{"with",c->id}});
    }

private slots:
    void onNew(){
        auto* s = tcp.nextPendingConnection();
        auto* c = new Client; c->sock = s; bySock.insert(s,c);
        connect(s,&QTcpSocket::readyRead,    this,[this,s]{ onRead(s); });
        connect(s,&QTcpSocket::disconnected, this,[this,s]{ onGone(s); });
        send(s, {{"type","hello"},{"msg","pt-chat-server"}});
        emit logMsg(QString("[conn] %1:%2").arg(s->peerAddress().toString()).arg(s->peerPort()));
    }
    void onRead(QTcpSocket* s){
        Client* c = bySock.value(s,nullptr); if(!c) return;
        c->buf += s->readAll();
        while(true){
            int pos=c->buf.indexOf('\n'); if(pos<0) break;
            QByteArray one=c->buf.left(pos); c->buf.remove(0,pos+1);
            QJsonParseError pe{}; auto doc=QJsonDocument::fromJson(one,&pe);
            if(pe.error!=QJsonParseError::NoError || !doc.isObject()){
                send(s,err("bad_json",pe.errorString())); continue;
            }
            handle(c,doc.object());
        }
    }
    void onGone(QTcpSocket* s){
        Client* c = bySock.take(s); if(!c) return;
        if(!c->id.isEmpty() && byId.value(c->id)==c) byId.remove(c->id);
        if(c->partner){ Client* p=c->partner; c->partner=nullptr; if(p->partner==c) p->partner=nullptr; notify(p,"partner_left",{{"id",c->id}}); }
        emit logMsg(QString("[gone] %1 %2").arg(c->id, c->role));
        s->deleteLater(); delete c;
        emit listsChanged(users(), pts(), pairs());
    }
    void handle(Client* c, const QJsonObject& m){
        const QString type = m.value("type").toString();
        if(type=="login"){
            const QString id=m.value("id").toString().trimmed();
            const QString role=m.value("role").toString().trimmed(); // "user"|"pt"
            if(id.isEmpty()||role.isEmpty()){ notify(c,"login",{{"ok",false},{"msg","id/role required"}}); return; }
            if(byId.contains(id)){ notify(c,"login",{{"ok",false},{"msg","id already online"}}); return; }
            c->id=id; c->role=role; byId.insert(id,c);
            notify(c,"login",{{"ok",true},{"id",id},{"role",role}});
            emit logMsg(QString("[login] %1 %2").arg(id, role));
            emit listsChanged(users(), pts(), pairs());
            return;
        }
        if(type=="set_partner"){
            const QString pid=m.value("partner_id").toString().trimmed();
            if(pid.isEmpty()){ notify(c,"set_partner",{{"ok",false},{"msg","partner_id empty"}}); return; }
            Client* p = byId.value(pid,nullptr);
            if(!p){ notify(c,"set_partner",{{"ok",false},{"msg","partner not found"}}); return; }
            if(p==c){ notify(c,"set_partner",{{"ok",false},{"msg","cannot pair with self"}}); return; }
            breakPair(c); breakPair(p);
            c->partner=p; p->partner=c;
            notify(c,"set_partner",{{"ok",true},{"with",p->id}});
            notify(p,"paired",     {{"with",c->id}});
            emit logMsg(QString("[pair] %1 <-> %2").arg(c->id,p->id));
            emit listsChanged(users(), pts(), pairs());
            return;
        }
        if(type=="chat"){
            const QString text=m.value("text").toString(); if(text.isEmpty()) return;
            if(!c->partner || !c->partner->sock){ notify(c,"chat_result",{{"ok",false},{"msg","no partner"}}); return; }
            send(c->partner->sock, {{"type","chat"},{"from",c->id},{"text",text}});
            notify(c,"chat_result",{{"ok",true}});
            emit logMsg(QString("[chat] %1 -> %2 : %3").arg(c->id, c->partner->id, text.left(60)));
            return;
        }
        if(type=="list_pts"){
            QJsonArray arr; for(auto it=byId.begin(); it!=byId.end(); ++it){ Client* x=it.value(); if(x && x->role=="pt") arr.append(x->id); }
            send(c->sock, {{"type","list_pts"},{"items",arr}});
            return;
        }
        send(c->sock, QJsonObject{{"type","error"},{"code","unknown_type"},{"msg",type}});
    }
};

// ---------------- UI ----------------
class ServerWindow : public QMainWindow {
    Q_OBJECT
public:
    ServerWindow() {
        setWindowTitle("PT Chat Server (UI)");
        resize(900,560);

        auto *central = new QWidget(this);
        setCentralWidget(central);
        auto *root = new QHBoxLayout(central);

        // left
        auto *left = new QVBoxLayout();
        auto *portRow = new QHBoxLayout();
        m_port = new QSpinBox; m_port->setRange(1,65535); m_port->setValue(5555);
        auto *startBtn = new QPushButton("Start");
        auto *stopBtn  = new QPushButton("Stop");
        portRow->addWidget(new QLabel("Port")); portRow->addWidget(m_port);
        portRow->addWidget(startBtn); portRow->addWidget(stopBtn);
        left->addLayout(portRow);

        m_users = new QListWidget; m_pts = new QListWidget;
        m_users->setSelectionMode(QAbstractItemView::SingleSelection);
        m_pts->setSelectionMode(QAbstractItemView::SingleSelection);
        auto *usersBox = new QGroupBox("Users (online)");
        auto *ptsBox   = new QGroupBox("PTs (online)");
        auto *uL = new QVBoxLayout(usersBox); uL->addWidget(m_users);
        auto *pL = new QVBoxLayout(ptsBox);   pL->addWidget(m_pts);
        left->addWidget(ptsBox,1);
        left->addWidget(usersBox,1);

        auto *pairRow = new QHBoxLayout();
        auto *pairBtn = new QPushButton("강제 페어");
        auto *unpairBtn = new QPushButton("선택 해제");
        pairRow->addWidget(pairBtn); pairRow->addWidget(unpairBtn);
        left->addLayout(pairRow);

        root->addLayout(left, 4);

        // right
        auto *right = new QVBoxLayout();
        m_pairs = new QTreeWidget; m_pairs->setColumnCount(2);
        m_pairs->setHeaderLabels({"A","B"});
        m_pairs->setRootIsDecorated(false);
        auto *pairsBox = new QGroupBox("현재 페어");
        auto *pbL = new QVBoxLayout(pairsBox); pbL->addWidget(m_pairs);
        right->addWidget(pairsBox, 3);

        m_log = new QTextEdit; m_log->setReadOnly(true);
        auto *logBox = new QGroupBox("Log");
        auto *lbL = new QVBoxLayout(logBox); lbL->addWidget(m_log);
        right->addWidget(logBox, 5);

        root->addLayout(right, 6);

        connect(startBtn, &QPushButton::clicked, this, [this]{
            if (core.isListening()) core.close();
            if (core.listen(static_cast<quint16>(m_port->value())))
                appendLog(QString("Listening on %1").arg(m_port->value()));
        });
        connect(stopBtn,  &QPushButton::clicked, this, [this]{ core.close(); appendLog("Stopped."); });
        connect(&core, &ServerCore::logMsg, this, &ServerWindow::appendLog);
        connect(&core, &ServerCore::listsChanged, this, &ServerWindow::refreshLists);
        connect(pairBtn, &QPushButton::clicked, this, [this]{
            auto u = currentText(m_users); auto p = currentText(m_pts);
            if(!u.isEmpty() && !p.isEmpty()) core.forcePair(u,p);
        });
        connect(unpairBtn, &QPushButton::clicked, this, [this]{
            const auto a = selectedPairEnd(); if(!a.isEmpty()) core.forceUnpair(a);
        });

        core.listen(5555);
    }

private slots:
    void appendLog(const QString& s){ m_log->append("• " + s.toHtmlEscaped()); }
    void refreshLists(const QStringList& users, const QStringList& pts,
                      const QList<QPair<QString,QString>>& pairs)
    {
        m_users->clear(); m_users->addItems(users);
        m_pts->clear();   m_pts->addItems(pts);
        m_pairs->clear();
        for (auto &pr : pairs) m_pairs->addTopLevelItem(new QTreeWidgetItem(QStringList{pr.first, pr.second}));
        m_pairs->header()->setSectionResizeMode(QHeaderView::Stretch);
    }

private:
    static QString currentText(QListWidget* w){ auto *it = w->currentItem(); return it? it->text() : QString(); }
    QString selectedPairEnd() const { auto *it = m_pairs->currentItem(); return it? it->text(0) : QString(); }

private:
    ServerCore core;
    QSpinBox* m_port{};
    QListWidget *m_users{}, *m_pts{};
    QTreeWidget *m_pairs{};
    QTextEdit *m_log{};
};

// main
int main(int argc, char** argv){
    QApplication app(argc, argv);
    ServerWindow w; w.show();
    return app.exec();
}

#include "pt_chat_server_ui.moc"
