#pragma once
#include <QtWidgets/QMainWindow>
#include <QtNetwork/QTcpSocket>

class QStackedWidget; class QLineEdit; class QToolButton;
class QLabel; class QListWidget; class QTextBrowser;

class PtWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit PtWindow(QWidget* parent=nullptr);

private slots:
    void onReadyRead();

private:
    void buildUi();
    void goLoginPage();
    void goChatPage();
    void connectToServer();
    void login();
    void requestUserList();
    void chooseSelectedUser();
    void unpair();
    void sendJson(const QJsonObject&);
    void handle(const QJsonObject&);
    void appendChat(const QString&, const QString&, const QDateTime&, bool);

    // UI
    QStackedWidget* m_pages{};
    QWidget* m_loginPage{}; QWidget* m_chatPage{};
    QLineEdit* m_idEdit{}; QLabel* m_connLbl{}; QToolButton* m_connectBtn{};
    QLineEdit* m_search{}; QToolButton* m_refresh{}; QListWidget* m_userList{};
    QToolButton* m_pairBtn{}; QToolButton* m_unpairBtn{}; QLabel* m_pairLbl{};
    QTextBrowser* m_chatView{}; QLineEdit* m_chatEdit{}; QToolButton* m_sendBtn{};

    // Net
    QTcpSocket* m_sock{};
    QByteArray m_buf;
    bool m_logged=false, m_paired=false;
    QString m_partnerId;
};
