#ifndef WIDGET_H
#define WIDGET_H

#include <QMainWindow>

#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlQuery>

#include <QVBoxLayout>
#include <QScrollArea>
#include <QLineEdit>
#include <QToolButton>

#include <QtCharts/QChartView>
#include <QtCharts/QChart>
#include <QtCharts/QLineSeries>
#include <QtCharts/QDateTimeAxis>
#include <QtCharts/QValueAxis>

#include <QTcpSocket>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>

#include <QListWidget>
#include <QTextBrowser>
#include <QTcpSocket>

QT_BEGIN_NAMESPACE
namespace Ui {class widget;}
QT_END_NAMESPACE

#include "home_training_widgets.h"

class widget : public QMainWindow
{
    Q_OBJECT

public:
    widget(QWidget *parent = nullptr);
    ~widget();


    HomeTrainingPanel* m_homePanel = nullptr;
    void setupHomeTrainingUi();

private:

    void create_id_button();         // 회원가입 버튼
    void login_button();             // 로그인 버튼
    void create_id_succese_button(); // 회원가입 완료 버튼
    void return_page_button();       // 로그인 화면으로 돌아가는 버튼
    void pw_change_button();         // 비밀번호 바꾸기 버튼
    void out_button();               // 로그아웃 버튼
    void ChEmailButton();            // 이메일 확인 버튼
    void pwcha_button();             // 비밀번호 변경 버튼
    void HOME_button();              // 홈 버튼
    void HEALTH_button();            // 헬스 버튼
    void HOMETRAINING_button();      // 홈트 버튼
    void BODYWEIGHT_button();        // 맨몸 운동 버튼
    void WORKOUTSTATS_button();      // 통계
    void PTCHATINGROOM_button();     // 피티 채팅 룸
    void mybt(); // 나의 정보 버튼
    void back_bt(); // 정보 화면에서 돌아가기 버튼
    void double_ch_id();
    void pw_show_button();

    // DB/인증 로직
    bool openDb(); // DB 연결
    bool createUser(); // 회원가입(DB 저장)
    bool id_Bt_clicked(); // 로그인 버튼 클릭
    bool check_id(const QString& email, const QString& pw); // 아이디/비번 확인
    bool pw_change(const QString& email,const QString& currentPw, const QString& newPw); // 비번 변경
    bool pwchange_check(); // 비번 변경 확인
    bool email_check_in(const QString& email); // 이메일 존재 확인
    bool email_check_button(); // 이메일 확인 버튼 처리
    void ensureTables(); //필요한 테이블 자동 생성
    bool saveSelectedFromContainer(const QString& category, QWidget* container);
    bool    m_isEmailChecked = false; // 중복검사 통과 여부
    QString m_emailCheckedValue;
    // 헬스(머신운동) 리스트 UI
    void setupExerciseListUi();                    // 검색바 + 리스트 컨테이너 구성(헬스)
    void filterExerciseItems(const QString& text); // 필터링(헬스)
    void addExerciseItem(const QString& name,
                         const QString& imagePath,
                         double weightKg,
                         int sets,
                         int repsPerSet);

    // 맨몸운동 리스트 UI
    void setupBodyweightListUi();                      // 검색바 + 리스트 컨테이너 구성(맨몸)
    void filterBodyweightItems(const QString& text);   // 필터링(맨몸)
    void addBodyweightItem(const QString& name,
                           const QString& imagePath,
                           int sets,
                           int repsPerSet);

private:
    Ui::widget *ui;

    QSqlDatabase db;

    // 현재 로그인 사용자 이메일(저장 시 필요)
    QString m_currentUserEmail;

    // 헬스 리스트 위젯 핸들
    QWidget*     m_exListContainer = nullptr;
    QVBoxLayout* m_exListLayout    = nullptr;
    QLineEdit*   m_searchEdit      = nullptr;
    QToolButton* m_clearBtn        = nullptr;
    QToolButton* m_saveBtn         = nullptr;

    // 맨몸 리스트 위젯 핸들
    QWidget*     m_bwListContainer = nullptr;
    QVBoxLayout* m_bwListLayout    = nullptr;
    QLineEdit*   m_bwSearchEdit    = nullptr;
    QToolButton* m_bwClearBtn      = nullptr;
    QToolButton* m_bwSaveBtn       = nullptr;

    // 홈 대시보드
    QWidget*     m_homeScrollContent   = nullptr;
    QVBoxLayout* m_homeScrollLayout    = nullptr;

    //추천 운동
    QWidget*     m_recoPanel           = nullptr;
    QWidget*     m_recoListContainer   = nullptr;
    QToolButton* m_recoSaveBtn         = nullptr;

    // 내 리스트+ 타이머
    QWidget*     m_myListPanel         = nullptr;
    QWidget*     m_myListContainer     = nullptr;

    QWidget*     m_statsContent   = nullptr;
    QVBoxLayout* m_statsLayout    = nullptr;
    QChartView*  m_timeChartView  = nullptr;
    QLabel*      m_statsSummaryLbl= nullptr;

    QChartView* m_weightChartView = nullptr;
    bool m_myInfoConnected = false;

    QWidget*      m_ptContent = nullptr;
    QHBoxLayout*  m_ptLayout  = nullptr;

    QLineEdit*    m_ptSearch  = nullptr;
    QToolButton*  m_ptRefresh = nullptr;
    QListWidget*  m_ptList    = nullptr;
    QToolButton*  m_pairBtn   = nullptr;
    QLabel*       m_pairLbl   = nullptr;

    QTextBrowser* m_chatView  = nullptr;
    QLineEdit*    m_chatEdit  = nullptr;
    QToolButton*  m_sendBtn   = nullptr;

    QTcpSocket*   m_chatSock  = nullptr;
    QByteArray    m_chatBuf;
    QString       m_partnerId;
    bool          m_ptLogged  = false;
    bool          m_ptPaired  = false;

    void setupHomeDashboardUi();     // HOME(스크롤에리어)에 두 패널 그릇 만들기
    void refreshHomePanels();        // 두 패널 동기 갱신(로그인 직후/홈 진입 시)
    void refreshRecommendations();   // 추천 운동 패널 채우기
    void refreshMySelectedList();    // 내 선택 리스트 + 타이머 행 채우기

    bool saveSelectedFromContainerMixed(QWidget* container);

    void goHome();




    void loadMyInfoPanel();                          // DB에서 정보 읽어 UI 채우기
    void renderGoalChart(double curW, double tgtW);  // 그래프 다시 그리기

    void setupWorkoutStatsUi();
    void refreshWorkoutStats();
    void renderWorkoutTimeChart(const QVector<QPair<QDate,int>>& dailySecs);

    void setupPtChatUi();
    void ptEnterRoom();                // 페이지 들어올 때 호출
    void ptConnect();
    void ptLogin();
    void ptRequestPtList();
    void ptChooseSelectedPT();

    void ptSendJson(const QJsonObject& o);
    void ptOnReadyRead();
    void ptHandle(const QJsonObject& m);

    void ptAppendChat(const QString& from, const QString& text, const QDateTime& ts, bool mine);
    void saveChatToDb(const QString& partner, const QString& sender, const QString& text, const QDateTime& ts);
    void loadChatHistory(const QString& partner);
};

#endif // WIDGET_H
