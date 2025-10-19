#include "ptwindow.h"

#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QTextBrowser>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QFrame>
#include <QtWidgets/QMessageBox>

#include <QtCore/QDateTime>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtNetwork/QHostAddress>
#include <QtCore/QDebug>

namespace {
const char* kPT_HOST = "10.10.21.116";   // ← 서버 IP/도메인
constexpr quint16 kPT_PORT = 5552;
}

PtWindow::PtWindow(QWidget* parent)
    : QMainWindow(parent)
{
    buildUi();

    // 소켓
    m_sock = new QTcpSocket(this);
    connect(m_sock, &QTcpSocket::connected, this, [this]{
        m_connLbl->setText("서버 연결됨. 로그인 중…");
        login();
    });
    connect(m_sock, &QTcpSocket::disconnected, this, [this]{
        m_logged = false; m_paired = false; m_partnerId.clear();
        m_pairLbl->setText("서버 연결 끊김");
        goLoginPage();
    });
    connect(m_sock, &QTcpSocket::readyRead, this, &PtWindow::onReadyRead);
}

void PtWindow::buildUi()
{
    setWindowTitle("PT 전용 로그인 · 채팅");
    setStyleSheet(R"(
        QMainWindow{ background:#111; color:#ddd; }
        QLabel{ color:#ddd; }
        QLineEdit{ background:#222; border:1px solid #444; border-radius:6px; padding:6px; color:#eee; }
        QToolButton, QPushButton{
            background:#2b2b2b; border:1px solid #555; border-radius:8px; padding:6px 10px; color:#eee;
        }
        QListWidget{ background:#1a1a1a; border:1px solid #444; border-radius:8px; color:#eee; }
        QTextBrowser{ background:#141414; border:1px solid #444; border-radius:8px; color:#eee; }
    )");

    m_pages = new QStackedWidget(this);
    setCentralWidget(m_pages);

    // ───────── 로그인 페이지 ─────────
    {
        m_loginPage = new QWidget(this);
        auto v = new QVBoxLayout(m_loginPage); v->setContentsMargins(32,32,32,32); v->setSpacing(16);

        auto title = new QLabel("PT 로그인", m_loginPage);
        title->setStyleSheet("font-size:22px; font-weight:700;");
        v->addWidget(title);

        auto row = new QHBoxLayout;
        auto idLbl = new QLabel("PT ID", m_loginPage);
        m_idEdit = new QLineEdit(m_loginPage);
        m_idEdit->setPlaceholderText("예: trainer_kim");
        row->addWidget(idLbl); row->addWidget(m_idEdit, 1);
        v->addLayout(row);

        m_connectBtn = new QToolButton(m_loginPage);
        m_connectBtn->setText("접속/로그인");
        m_connLbl = new QLabel("대기 중…", m_loginPage);

        auto row2 = new QHBoxLayout;
        row2->addWidget(m_connectBtn);
        row2->addSpacing(12);
        row2->addWidget(m_connLbl, 1);
        v->addLayout(row2);
        v->addStretch(1);

        connect(m_connectBtn, &QToolButton::clicked, this, [this]{
            if (m_idEdit->text().trimmed().isEmpty()) {
                QMessageBox::information(this, "입력", "PT ID를 입력하세요.");
                return;
            }
            connectToServer();
        });

        m_pages->addWidget(m_loginPage);
    }

    // ───────── 채팅 페이지 ─────────
    {
        m_chatPage = new QWidget(this);
        auto root = new QHBoxLayout(m_chatPage);
        root->setContentsMargins(16,16,16,16);
        root->setSpacing(12);

        // 좌: 목록/검색/페어링
        auto left = new QFrame(m_chatPage);
        left->setStyleSheet("QFrame{background:#1b1b1b;border:1px solid #333;border-radius:10px;}");
        auto lv = new QVBoxLayout(left); lv->setContentsMargins(10,10,10,10); lv->setSpacing(8);

        m_search = new QLineEdit(left); m_search->setPlaceholderText("회원 검색");
        m_refresh= new QToolButton(left); m_refresh->setText("새로고침");

        auto srow = new QHBoxLayout; srow->addWidget(m_search,1); srow->addWidget(m_refresh);
        lv->addLayout(srow);

        m_userList = new QListWidget(left);
        lv->addWidget(m_userList,1);

        m_pairBtn = new QToolButton(left);  m_pairBtn->setText("선택한 회원과 연결");
        m_unpairBtn = new QToolButton(left); m_unpairBtn->setText("연결 해제");
        lv->addWidget(m_pairBtn);
        lv->addWidget(m_unpairBtn);

        // 우: 상태/채팅
        auto right = new QFrame(m_chatPage);
        right->setStyleSheet("QFrame{background:#1b1b1b;border:1px solid #333;border-radius:10px;}");
        auto rv = new QVBoxLayout(right); rv->setContentsMargins(10,10,10,10); rv->setSpacing(8);

        m_pairLbl = new QLabel("연결되지 않음", right);
        m_pairLbl->setStyleSheet("font-weight:700;color:#ccc;");
        rv->addWidget(m_pairLbl);

        m_chatView = new QTextBrowser(right);
        rv->addWidget(m_chatView,1);

        m_chatEdit = new QLineEdit(right); m_chatEdit->setPlaceholderText("메시지를 입력하세요");
        m_sendBtn  = new QToolButton(right); m_sendBtn->setText("보내기");
        auto irow = new QHBoxLayout; irow->addWidget(m_chatEdit,1); irow->addWidget(m_sendBtn);
        rv->addLayout(irow);

        root->addWidget(left,  3);
        root->addWidget(right, 7);

        // 이벤트
        connect(m_refresh, &QToolButton::clicked, this, &PtWindow::requestUserList);
        connect(m_search, &QLineEdit::textChanged, this, [this](const QString& t){
            for (int i=0;i<m_userList->count();++i)
                m_userList->item(i)->setHidden(!m_userList->item(i)->text().contains(t, Qt::CaseInsensitive));
        });
        connect(m_pairBtn,  &QToolButton::clicked, this, &PtWindow::chooseSelectedUser);
        connect(m_unpairBtn,&QToolButton::clicked, this, &PtWindow::unpair);

        connect(m_sendBtn,  &QToolButton::clicked, this, [this]{
            const QString msg = m_chatEdit->text().trimmed(); if (msg.isEmpty()) return;
            sendJson({{"type","chat"},{"text",msg}});
            appendChat("me", msg, QDateTime::currentDateTime(), true);
            m_chatEdit->clear();
        });
        connect(m_chatEdit, &QLineEdit::returnPressed, m_sendBtn, &QToolButton::click);

        m_pages->addWidget(m_chatPage);
    }

    goLoginPage();
}

void PtWindow::goLoginPage() { m_pages->setCurrentWidget(m_loginPage); }
void PtWindow::goChatPage()  { m_pages->setCurrentWidget(m_chatPage); }

void PtWindow::connectToServer()
{
    if (m_sock->state()==QTcpSocket::ConnectedState ||
        m_sock->state()==QTcpSocket::ConnectingState) return;

    m_connLbl->setText(QString("서버 접속 중… %1:%2").arg(kPT_HOST).arg(kPT_PORT));
    m_sock->connectToHost(QString::fromUtf8(kPT_HOST), kPT_PORT);
}

void PtWindow::login()
{
    // 공백 제거/보정
    QString id = m_idEdit->text().trimmed(); id.replace(' ','_');
    sendJson({{"type","login"},{"id",id},{"role","pt"}});
}

void PtWindow::requestUserList()
{
    // 서버 구현에 따라 타입이 다를 수 있어요. 기본은 list_users.
    sendJson({{"type","list_users"}});
}

void PtWindow::chooseSelectedUser()
{
    auto *it = m_userList->currentItem();
    if (!it) { QMessageBox::information(this,"선택","회원을 선택하세요."); return; }
    const QString uid = it->data(Qt::UserRole).toString().isEmpty() ? it->text() : it->data(Qt::UserRole).toString();
    sendJson({{"type","set_partner"},{"partner_id",uid}});
}

void PtWindow::unpair()
{
    sendJson({{"type","unpair"}});
}

void PtWindow::sendJson(const QJsonObject& o)
{
    if (m_sock->state()!=QTcpSocket::ConnectedState) return;
    QByteArray b = QJsonDocument(o).toJson(QJsonDocument::Compact);
    b.append('\n');
    m_sock->write(b);
}

void PtWindow::onReadyRead()
{
    m_buf += m_sock->readAll();
    while (true) {
        int pos = m_buf.indexOf('\n'); if (pos < 0) break;
        QByteArray one = m_buf.left(pos);
        m_buf.remove(0, pos+1);

        QJsonParseError pe{};
        auto doc = QJsonDocument::fromJson(one, &pe);
        if (pe.error!=QJsonParseError::NoError || !doc.isObject()) continue;
        handle(doc.object());
    }
}

void PtWindow::handle(const QJsonObject& m)
{
    const QString type = m.value("type").toString();

    if (type=="hello") { /* optional */ return; }

    if (type=="login") {
        const bool ok = m.value("ok").toBool();
        m_logged = ok;
        if (ok) {
            m_connLbl->setText("로그인 성공");
            goChatPage();
            requestUserList();
        } else {
            m_connLbl->setText("로그인 실패");
            QMessageBox::warning(this,"로그인","로그인 실패");
        }
        return;
    }

    if (type=="list_users") {
        m_userList->clear();
        const auto arr = m.value("items").toArray();
        for (const auto& v : arr) {
            const QString uid = v.toString();
            auto *it = new QListWidgetItem(uid);
            it->setData(Qt::UserRole, uid);
            m_userList->addItem(it);
        }
        if (m_userList->count()==0)
            m_userList->addItem(new QListWidgetItem("온라인 회원이 없습니다"));
        return;
    }

    if (type=="set_partner") {
        const bool ok = m.value("ok").toBool();
        if (ok) {
            m_partnerId = m.value("with").toString();
            m_paired = true;
            m_pairLbl->setText(QString("연결됨: %1").arg(m_partnerId));
            m_chatView->clear();
        } else {
            QMessageBox::warning(this,"연결 실패", m.value("msg").toString());
        }
        return;
    }

    if (type=="paired") {
        // 회원 측에서 먼저 연결 시도했을 때
        m_partnerId = m.value("with").toString();
        m_paired = true;
        m_pairLbl->setText(QString("연결됨: %1").arg(m_partnerId));
        m_chatView->clear();
        return;
    }

    if (type=="unpaired" || type=="partner_left") {
        m_paired = false;
        m_partnerId.clear();
        m_pairLbl->setText(type=="partner_left" ? "상대가 나갔습니다" : "연결 해제됨");
        return;
    }

    if (type=="chat") {
        const QString from = m.value("from").toString();
        const QString text = m.value("text").toString();
        const QDateTime ts = QDateTime::currentDateTime();
        appendChat(from, text, ts, /*mine=*/false);
        return;
    }

    if (type=="error") {
        qWarning() << "server error:" << m;
        return;
    }
}

void PtWindow::appendChat(const QString& from, const QString& text, const QDateTime& ts, bool mine)
{
    const QString who  = mine ? "나" : from;
    const QString when = ts.toString("MM/dd hh:mm");
    const QString line = QString("<span style='color:%1'>[%2] <b>%3</b></span> %4")
                         .arg(mine ? "#2F80ED" : "#27AE60")
                         .arg(when)
                         .arg(who.toHtmlEscaped())
                         .arg(text.toHtmlEscaped());
    m_chatView->append(line);
}
