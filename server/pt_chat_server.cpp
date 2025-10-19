#include <QtCore>
#include <QtNetwork>

struct Client {
    QTcpSocket* sock = nullptr;
    QString id;
    QString role;        // "user" | "pt"
    QByteArray buf;
    Client* partner = nullptr;
};

class Server : public QObject {
    Q_OBJECT
public:
    explicit Server(quint16 port = 5555, QObject* parent=nullptr) : QObject(parent) {
        connect(&tcp, &QTcpServer::newConnection, this, &Server::onNew);
        if (!tcp.listen(QHostAddress::Any, port)) {
            qFatal("listen failed: %s", qPrintable(tcp.errorString()));
        }
        qInfo() << "[PT-CHAT] listen on" << port;
    }

private:
    QTcpServer tcp;
    QHash<QTcpSocket*, Client*> bySock;
    QHash<QString, Client*>     byId;

    static QByteArray line(const QJsonObject& o){
        QByteArray b = QJsonDocument(o).toJson(QJsonDocument::Compact);
        b.append('\n'); return b;
    }
    static QJsonObject err(const QString& code, const QString& msg = {}){
        QJsonObject o{{"type","error"},{"code",code}}; if(!msg.isEmpty()) o["msg"]=msg; return o;
    }
    void send(QTcpSocket* s, const QJsonObject& o){ if(s) s->write(line(o)); }
    void notify(Client* c, const QString& t, const QJsonObject& extra = {}){
        if(!c||!c->sock) return; QJsonObject o{{"type",t}}; for(auto it=extra.begin(); it!=extra.end(); ++it) o[it.key()]=it.value(); send(c->sock,o);
    }
    void breakPair(Client* c){
        if(!c) return;
        if(c->partner){
            Client* p=c->partner; c->partner=nullptr; if(p->partner==c) p->partner=nullptr;
            notify(c,"unpaired",{{"with",p->id}}); notify(p,"unpaired",{{"with",c->id}});
        }
    }

private slots:
    void onNew(){
        auto* s = tcp.nextPendingConnection();
        auto* c = new Client; c->sock = s; bySock.insert(s,c);
        connect(s,&QTcpSocket::readyRead,    this,[this,s]{ onRead(s); });
        connect(s,&QTcpSocket::disconnected, this,[this,s]{ onGone(s); });
        send(s, {{"type","hello"},{"msg","pt-chat-server"}});
        qInfo() << "[conn]" << s->peerAddress().toString() << s->peerPort();
    }
    void onRead(QTcpSocket* s){
        Client* c = bySock.value(s,nullptr); if(!c) return;
        c->buf += s->readAll();
        while(true){
            int pos=c->buf.indexOf('\n'); if(pos<0) break;
            QByteArray one=c->buf.left(pos); c->buf.remove(0,pos+1);
            QJsonParseError pe{}; auto doc=QJsonDocument::fromJson(one,&pe);
            if(pe.error!=QJsonParseError::NoError || !doc.isObject()){ send(s,err("bad_json",pe.errorString())); continue; }
            handle(c,doc.object());
        }
    }
    void onGone(QTcpSocket* s){
        Client* c = bySock.take(s); if(!c) return;
        if(!c->id.isEmpty() && byId.value(c->id)==c) byId.remove(c->id);
        if(c->partner){
            Client* p=c->partner; c->partner=nullptr; if(p->partner==c) p->partner=nullptr;
            notify(p,"partner_left",{{"id",c->id}});
        }
        qInfo() << "[gone]" << c->id << c->role;
        s->deleteLater(); delete c;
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
            qInfo() << "[login]" << id << role; return;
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
            notify(p,"paired",     {{ "with",c->id}});
            qInfo() << "[pair]" << c->id << "<->" << p->id; return;
        }

        if(type=="chat"){
            const QString text=m.value("text").toString(); if(text.isEmpty()) return;
            if(!c->partner || !c->partner->sock){ notify(c,"chat_result",{{"ok",false},{"msg","no partner"}}); return; }
            send(c->partner->sock, {{"type","chat"},{"from",c->id},{"text",text}});
            notify(c,"chat_result",{{"ok",true}}); return;
        }

        if(type=="list_pts"){
            QJsonArray arr; for(auto it=byId.begin(); it!=byId.end(); ++it){ Client* x=it.value(); if(x && x->role=="pt") arr.append(x->id); }
            send(c->sock, {{"type","list_pts"},{"items",arr}}); return;
        }

        send(c->sock, err("unknown_type", type));
    }
};

int main(int argc, char** argv){
    QCoreApplication app(argc, argv);
    quint16 port=5555;
    if(app.arguments().size()>=2){ bool ok=false; int p=app.arguments().at(1).toInt(&ok); if(ok && p>0 && p<65536) port=static_cast<quint16>(p); }
    Server s(port);
    return app.exec();
}

#include "pt_chat_server.moc"
