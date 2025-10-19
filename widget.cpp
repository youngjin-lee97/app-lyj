#include "widget.h"      // widget 클래스 선언 포함
#include "ui_widget.h"   // 자동 생성된 UI 클래스 포함

#include <QDebug>
#include <QMessageBox>
#include <QLineEdit>
#include <QCryptographicHash>
#include <QRegularExpression>
#include <QtSql/QSqlError>
#include <QSqlQuery>
#include <QSqlError>

// ui 모듈
#include <QLabel>
#include <QToolButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QCheckBox>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QVBoxLayout>
#include <QPixmap>
#include <QVector>
#include <QFrame>
#include <QSizePolicy>
#include <QTimer>
#include <QDateTime>
#include <functional>
#include <QtCharts/QChartView>
#include <QtCharts/QChart>
#include <QtCharts/QLineSeries>
#include <QtCharts/QDateTimeAxis>
#include <QtCharts/QValueAxis>
#include <QPainter>
#include <QtCharts/QSplineSeries>
#include <QtCharts/QScatterSeries>


namespace {
const char* kPT_HOST = "10.10.21.116";   // 서버 PC IP 또는 도메인
constexpr quint16 kPT_PORT = 5552;
}



class TimerRow : public QFrame
{
public:
    // onFinish(plannedSec, actualSec, start_ts, end_ts)
    explicit TimerRow(const QString& exerciseName,
                      std::function<void(int,int,const QDateTime&,const QDateTime&)> onFinish,
                      QWidget* parent = nullptr)
        : QFrame(parent), m_name(exerciseName), m_onFinish(std::move(onFinish))
    {
        setFrameShape(QFrame::StyledPanel);
        setStyleSheet("background:#212121; border:1px solid #444; border-radius:8px;");
        setMinimumHeight(52);

        auto lay = new QHBoxLayout(this);
        lay->setContentsMargins(10,6,10,6);
        lay->setSpacing(10);

        m_lblName = new QLabel(m_name, this);
        m_lblName->setMinimumWidth(180);
        m_lblName->setStyleSheet("font-weight:600;");

        m_min = new QSpinBox(this);
        m_min->setRange(0, 180);
        m_min->setValue(1);
        m_min->setSuffix(" 분");

        m_sec = new QSpinBox(this);
        m_sec->setRange(0, 59);
        m_sec->setSuffix(" 초");

        m_btn = new QToolButton(this);
        m_btn->setText("Start");

        m_left = new QLabel("00:00", this);
        m_left->setMinimumWidth(70);
        m_left->setAlignment(Qt::AlignCenter);

        lay->addWidget(m_lblName, 1);
        lay->addWidget(m_min);
        lay->addWidget(m_sec);
        lay->addWidget(m_btn);
        lay->addWidget(m_left);

        m_timer = new QTimer(this);
        m_timer->setInterval(1000);

        // 타이머 틱
        connect(m_timer, &QTimer::timeout, this, [this]{
            if (m_remain <= 0) { stopAndSave(/*completed=*/true); return; }
            m_remain -= 1;
            updateRemainLabel();
        });

        // Start/Stop
        connect(m_btn, &QToolButton::clicked, this, [this]{
            if (!m_running) start();
            else            stopAndSave(/*completed=*/false);
        });
    }

private:
    void start() {
        const int planned = m_min->value()*60 + m_sec->value();
        if (planned <= 0) {
            QMessageBox::information(this, "안내", "타이머 시간을 설정하세요.");
            return;
        }
        m_planned = planned;
        m_remain  = planned;
        m_started = QDateTime::currentDateTime();

        m_min->setEnabled(false);
        m_sec->setEnabled(false);
        m_running = true;
        m_btn->setText("Stop");
        updateRemainLabel();
        m_timer->start();
    }

    void stopAndSave(bool completed) {
        m_timer->stop();
        m_running = false;
        m_btn->setText("Start");
        m_min->setEnabled(true);
        m_sec->setEnabled(true);

        const int actual = m_planned - m_remain;
        const QDateTime ended = QDateTime::currentDateTime();

        if (m_planned > 0 && m_onFinish) {
            m_onFinish(m_planned, std::max(0, actual), m_started, ended);
        }
        // 초기화
        m_remain = 0;
        updateRemainLabel();
    }

    void updateRemainLabel() {
        int m = m_remain / 60;
        int s = m_remain % 60;
        m_left->setText(QString("%1:%2").arg(m,2,10,QChar('0')).arg(s,2,10,QChar('0')));
    }

private:
    QString m_name;
    QLabel* m_lblName = nullptr;
    QSpinBox* m_min   = nullptr;
    QSpinBox* m_sec   = nullptr;
    QToolButton* m_btn= nullptr;
    QLabel* m_left    = nullptr;

    QTimer* m_timer   = nullptr;
    bool m_running    = false;
    int  m_planned    = 0;
    int  m_remain     = 0;
    QDateTime m_started;

    std::function<void(int,int,const QDateTime&,const QDateTime&)> m_onFinish;
};

class ExerciseItemWidget : public QFrame
{
public:
    // 기존 시그니처와의 하위호환을 위해 parent 가 6번째, withWeight 가 7번째 인자로 옴
    ExerciseItemWidget(const QString& name,
                       const QString& imgPath,
                       double weightKg,
                       int sets,
                       int repsPerSet,
                       QWidget* parent = nullptr,
                       bool withWeight = true)
        : QFrame(parent)
        , m_withWeight(withWeight)
    {
        setFrameShape(QFrame::StyledPanel);
        setLineWidth(1);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setMinimumHeight(140);

        setAttribute(Qt::WA_StyledBackground, true);
        setStyleSheet("background-color:#2b2b2b; border:1px solid #444; border-radius:8px;");

        // 좌: 이미지
        imageLabel = new QLabel(this);
        imageLabel->setFixedSize(70,80);
        imageLabel->setAlignment(Qt::AlignCenter);
        imageLabel->setStyleSheet("background:#222;");
        if(!imgPath.isEmpty()){
            QPixmap px(imgPath);
            if(!px.isNull())
                imageLabel->setPixmap(px.scaled(imageLabel->size(),
                                                Qt::KeepAspectRatio,
                                                Qt::SmoothTransformation));
        }

        // 가운데: 운동명
        nameLabel = new QLabel(name, this);
        nameLabel->setStyleSheet("font-weight:600; font-size:16px;");

        // 선택 체크박스
        selectCheck = new QCheckBox("선택",this);
        selectCheck->setChecked(false);
        connect(selectCheck, &QCheckBox::toggled, this, [this](bool on){
            this->setStyleSheet(on
                                    ? "background-color:#334; border:1px solid #556; border-radius:8px;"
                                    : "background-color:#2b2b2b; border:1px solid #444; border-radius:8px;");
        });

        // 우측 입력들: 세트/횟수는 항상 존재, 중량은 옵션
        if (m_withWeight) {
            weightSpin = new QDoubleSpinBox(this);
            weightSpin->setRange(0.0, 999.0);
            weightSpin->setDecimals(1);
            weightSpin->setSingleStep(2.5);
            weightSpin->setSuffix(" kg");
            weightSpin->setValue(weightKg);
        } else {
            weightSpin = nullptr; // 맨몸은 중량 없음
        }

        setsSpin = new QSpinBox(this);
        setsSpin->setRange(1, 20);
        setsSpin->setValue(qMax(1, sets));

        repsSpin = new QSpinBox(this);
        repsSpin->setRange(1, 200);
        repsSpin->setValue(qMax(1, repsPerSet));
        repsSpin->setSuffix(" 개");

        // 레이아웃
        auto grid = new QGridLayout;
        grid->setContentsMargins(8,8,4,4);
        grid->setHorizontalSpacing(10);
        grid->setVerticalSpacing(4);

        grid->addWidget(imageLabel, 0, 0, 2, 1);

        auto titleRow = new QHBoxLayout;
        titleRow->setContentsMargins(0,0,0,0);
        titleRow->addWidget(nameLabel);
        titleRow->addStretch();
        titleRow->addWidget(selectCheck);
        grid->addLayout(titleRow, 0, 1, 1, 3);

        if (m_withWeight) {
            // 열: (1)중량 (2)세트 (3)개수
            grid->addWidget(new QLabel("중량", this), 1, 1);
            grid->addWidget(new QLabel("세트", this), 1, 2);
            grid->addWidget(new QLabel("개수", this), 1, 3);

            grid->addWidget(weightSpin, 2, 1);
            grid->addWidget(setsSpin,   2, 2);
            grid->addWidget(repsSpin,   2, 3);
        } else {
            // 열: (1)세트 (2)개수  ← 중량 칸 제거
            grid->addWidget(new QLabel("세트", this), 1, 1);
            grid->addWidget(new QLabel("개수", this), 1, 2);

            grid->addWidget(setsSpin, 2, 1);
            grid->addWidget(repsSpin, 2, 2);
            grid->setColumnStretch(3, 1); // 오른쪽 여백
        }

        auto v = new QVBoxLayout(this);
        v->setContentsMargins(8,8,8,8);
        v->setSpacing(6);
        v->addLayout(grid);
        v->addStretch();
    }

    bool isSelected() const { return selectCheck && selectCheck->isChecked(); }
    double weight() const   { return weightSpin ? weightSpin->value() : 0.0; } // 맨몸이면 0 반환
    int sets() const        { return setsSpin->value(); }
    int reps() const        { return repsSpin->value(); }
    QString exerciseName() const { return nameLabel ? nameLabel->text() : QString(); }

private:
    bool             m_withWeight = true;
    QLabel*          imageLabel   = nullptr;
    QLabel*          nameLabel    = nullptr;
    QCheckBox*       selectCheck  = nullptr;
    QDoubleSpinBox*  weightSpin   = nullptr; // 맨몸에서는 nullptr
    QSpinBox*        setsSpin     = nullptr;
    QSpinBox*        repsSpin     = nullptr;
};


// ──────────────────────────────────────────────────────────────

widget::widget(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::widget)
{
    ui->setupUi(this);
    ui->label->setAlignment(Qt::AlignCenter);
    ui->label->setScaledContents(true);
    ui->verticalLayout->setAlignment(ui->label, Qt::AlignHCenter);
    ui->verticalLayout->setAlignment(ui->label, Qt::AlignVCenter);
    ui->stackedWidget->setCurrentIndex(0);

    if(!openDb()){
        QMessageBox::warning(this,"DB연결 실패","데이터베이스 연결 실패입니다.");
    } else {
        ensureTables();
    }

    create_id_button();

    login_button();

    create_id_succese_button();

    return_page_button();

    pw_change_button();

    out_button();

    ChEmailButton();

    pwcha_button();

    HOME_button();

    HEALTH_button();

    HOMETRAINING_button();

    BODYWEIGHT_button();

    WORKOUTSTATS_button();

    PTCHATINGROOM_button();

    mybt();

    back_bt();

    double_ch_id();

    pw_show_button();

    setupExerciseListUi();
    addExerciseItem("[가슴] 체스트 프레스",":/new/prefix1/health/444.png", 60.0,5,8);
    addExerciseItem("[가슴/삼두] 시티드 딥",":/new/prefix1/health/2.png", 60.0,5,8);
    addExerciseItem("[가슴] 펙 덱 플라이",":/new/prefix1/health/3.png", 60.0,5,8);
    addExerciseItem("[가슴] 인클라인 체스트 프레스",":/new/prefix1/health/4.png", 60.0,5,8);
    addExerciseItem("[가슴] 시티드 체스트 프레스",":/new/prefix1/health/5.png", 60.0,5,8);
    addExerciseItem("[가슴] 케이블 크로스오버",":/new/prefix1/health/6.png", 60.0,5,8);
    addExerciseItem("[가슴/삼두] 딥스",":/new/prefix1/health/7.png", 60.0,5,8);
    addExerciseItem("[가슴] 인클라인 벤치 프레스",":/new/prefix1/health/8.png", 60.0,5,8);
    addExerciseItem("[가슴] 벤치 프레스",":/new/prefix1/health/9.png", 60.0,5,8);
    addExerciseItem("[등] 로우로우",":/new/prefix1/health/10.png", 60.0,5,8);
    addExerciseItem("[등] 케이블 풀오버",":/new/prefix1/health/11.png", 60.0,5,8);
    addExerciseItem("[등] 와이드 풀다운(프론트)",":/new/prefix1/health/12.png", 60.0,5,8);
    addExerciseItem("[등] 와이드 풀다운(리어)",":/new/prefix1/health/13.png", 60.0,5,8);
    addExerciseItem("[등] 시티드 로우",":/new/prefix1/health/111.png", 60.0,5,8);
    addExerciseItem("[등] 롱 풀",":/new/prefix1/health/15.png", 60.0,5,8);
    addExerciseItem("[등] 로만 체어",":/new/prefix1/health/16.png", 60.0,5,8);
    addExerciseItem("[등] 랫 풀 다운",":/new/prefix1/health/17.png", 60.0,5,8);
    addExerciseItem("[등] 친업",":/new/prefix1/health/18.png", 60.0,5,8);
    addExerciseItem("[등] T바 로우",":/new/prefix1/health/19.png", 60.0,5,8);
    addExerciseItem("[어깨] 숄더 프레스",":/new/prefix1/health/20.png", 60.0,5,8);
    addExerciseItem("[어깨] 케이블 사이드 레터럴 레이즈",":/new/prefix1/health/21.png", 60.0,5,8);
    addExerciseItem("[어깨] 리얼덴트",":/new/prefix1/health/22.png", 60.0,5,8);
    addExerciseItem("[어깨] 벤트오버 레터럴 레이즈",":/new/prefix1/health/23.png", 60.0,5,8);
    addExerciseItem("[어깨] 케이블 프론트 레이즈",":/new/prefix1/health/24.png", 60.0,5,8);
    addExerciseItem("[어깨] 스탠딩 레터럴 레이즈",":/new/prefix1/health/25.png", 60.0,5,8);
    addExerciseItem("[어깨] 숄더 프레스",":/new/prefix1/health/26.png", 60.0,5,8);
    addExerciseItem("[어깨] 사이드 레터럴 레이즈",":/new/prefix1/health/27.png", 60.0,5,8);
    addExerciseItem("[어깨] 비하인드 넥 프레스",":/new/prefix1/health/28.png", 60.0,5,8);
    addExerciseItem("[어깨] 밀리터리 프레스",":/new/prefix1/health/29.png", 60.0,5,8);
    addExerciseItem("[대퇴] 힙 어브덕션",":/new/prefix1/health/30.png", 60.0,5,8);
    addExerciseItem("[대퇴] 케이블 사이드 레그 레이즈",":/new/prefix1/health/31.png", 60.0,5,8);
    addExerciseItem("[대퇴] 케이블 레그킥백",":/new/prefix1/health/32.png", 60.0,5,8);
    addExerciseItem("[대퇴] 레그 익스텐션",":/new/prefix1/health/33.png", 60.0,5,8);
    addExerciseItem("[대퇴] 핵 스쿼트",":/new/prefix1/health/34.png", 60.0,5,8);
    addExerciseItem("[대퇴] 파워 레그 프레스",":/new/prefix1/health/35.png", 60.0,5,8);
    addExerciseItem("[대퇴] 레그 프레스",":/new/prefix1/health/36.png", 60.0,5,8);
    addExerciseItem("[대퇴] 레그 컬",":/new/prefix1/health/37.png", 60.0,5,8);
    addExerciseItem("[대퇴] 레그 익스텐션",":/new/prefix1/health/38.png", 60.0,5,8);
    addExerciseItem("[대퇴] 스쿼트",":/new/prefix1/health/39.png", 60.0,5,8);
    addExerciseItem("[대퇴] 런지",":/new/prefix1/health/40.png", 60.0,5,8);
    addExerciseItem("[이두] 암 컬",":/new/prefix1/health/41.png", 60.0,5,8);
    addExerciseItem("[삼두/복근] 케이블 프레스 다운",":/new/prefix1/health/42.png", 60.0,5,8);
    addExerciseItem("[복근] 레그 레이즈",":/new/prefix1/health/43.png", 60.0,5,8);
    addExerciseItem("[복근] 행잉 레그 레이즈",":/new/prefix1/health/44.png", 60.0,5,8);
    addExerciseItem("[복근] 로타리토로소",":/new/prefix1/health/45.png", 60.0,5,8);
    addExerciseItem("[복근] 업도미널",":/new/prefix1/health/46.png", 60.0,5,8);
    addExerciseItem("[복근] 싯 업 보드",":/new/prefix1/health/47.png", 60.0,5,8);
    addExerciseItem("[복근] 케이블 크런치",":/new/prefix1/health/48.png", 60.0,5,8);
    addExerciseItem("[종아리] 스탠딩 카프레이즈",":/new/prefix1/health/49.png", 60.0,5,8);
    addExerciseItem("[대퇴/종아리] 리버스 하이퍼",":/new/prefix1/health/49.png", 60.0,5,8);
    addExerciseItem("[등] 프론트 로우",":/new/prefix1/health/51.png", 60.0,5,8);
    addExerciseItem("[등] 시티드 로우",":/new/prefix1/health/52.png", 60.0,5,8);
    addExerciseItem("[대퇴] 닐링레그컬",":/new/prefix1/health/222.png", 60.0,5,8);
    addExerciseItem("[복근] 무빙 레그 레이즈",":/new/prefix1/health/54.png", 60.0,5,8);
    addExerciseItem("[대퇴] 립 쓰러스트",":/new/prefix1/health/55.png", 60.0,5,8);
    addExerciseItem("[대퇴] 힙어브덕션",":/new/prefix1/health/56.png", 60.0,5,8);

    // 홈트 패널(기존)
    setupHomeTrainingUi();

    // 맨몸운동 UI
    setupBodyweightListUi();
    addBodyweightItem("[맨몸] 팔굽혀펴기",           ":/new/prefix1/body/001.png", 4, 15);
    addBodyweightItem("[맨몸] 턱걸이",           ":/new/prefix1/body/002.png", 5, 20);
    addBodyweightItem("[맨몸] 플랭크",             ":/new/prefix1/body/003.png", 4, 12);
    addBodyweightItem("[맨몸] 물구나무 푸쉬업",       ":/new/prefix1/body/004.png", 5, 8);
    addBodyweightItem("[맨몸] 스쿼트",       ":/new/prefix1/body/005.png", 4, 10);
    addBodyweightItem("[맨몸] 런지",":/new/prefix1/body/006.png", 3, 30);
    addBodyweightItem("[맨몸] 점프 스쿼트",  ":/new/prefix1/body/007.png", 4, 30);
    addBodyweightItem("[맨몸] 윗몸 일으키기",             ":/new/prefix1/body/008.png", 3, 15);
    addBodyweightItem("[맨몸] 레그레이즈",":/new/prefix1/body/009.png", 3, 30);
    addBodyweightItem("[맨몸] 사이드 플랭크",":/new/prefix1/body/0010.png", 3, 30);
    addBodyweightItem("[맨몸] 버피",":/new/prefix1/body/0011.png", 3, 30);
    addBodyweightItem("[맨몸] 점핑잭",":/new/prefix1/body/0012.png", 3, 30);
    addBodyweightItem("[맨몸] 하이니",":/new/prefix1/body/0013.png", 3, 30);
    addBodyweightItem("[맨몸] 스케이터 점프",":/new/prefix1/body/0014.png", 3, 30);
    addBodyweightItem("[맨몸] 브로드 점프",":/new/prefix1/body/0015.png", 3, 30);
    addBodyweightItem("[맨몸] 베어 크롤",":/new/prefix1/body/0016.png", 3, 30);
    addBodyweightItem("[맨몸] 그랩 워",":/new/prefix1/body/0017.png", 3, 30);

    setupHomeDashboardUi();

    setupWorkoutStatsUi();

    setupPtChatUi();
}

widget::~widget()
{
    if(db.isOpen()) db.close();
    delete ui;
}

// 홈트 패널 구성 (기존
void widget::setupHomeTrainingUi()
{
    ui->HomeArea->setWidgetResizable(true);

    QWidget* host = ui->HomeArea->widget();
    if (!host) {
        host = new QWidget(ui->HomeArea);
        ui->HomeArea->setWidget(host);
    }

    auto lay = qobject_cast<QVBoxLayout*>(host->layout());
    if (!lay) {
        lay = new QVBoxLayout(host);
        lay->setContentsMargins(8,8,8,8);
        lay->setSpacing(8);
    }

    m_homePanel = new HomeTrainingPanel(host);
    m_homePanel->setDatabase(db); // 기본 연결 사용
    lay->addWidget(m_homePanel);

    // 초기 아이템 예시(홈트)
    m_homePanel->addExerciseItem("아령",               ":/new/prefix1/home/01.png", 0.0, 3, 15);
    m_homePanel->addExerciseItem("세라밴드",          ":/new/prefix1/home/02.png", 0,   4, 12);
    m_homePanel->addExerciseItem("필라테스 서클",     ":/new/prefix1/home/03.png", 3,   3, 30);
    m_homePanel->addExerciseItem("폼롤러",             ":/new/prefix1/home/04.png", 1,   3, 12);
    m_homePanel->addExerciseItem("짐스틱",             ":/new/prefix1/home/05.png", 1,   3, 12);
    m_homePanel->addExerciseItem("케틀벨",             ":/new/prefix1/home/06.png", 1,   3, 12);
    m_homePanel->addExerciseItem("줄넘기",             ":/new/prefix1/home/07.png", 1,   3, 12);
    m_homePanel->addExerciseItem("훌라우프",           ":/new/prefix1/home/08.png", 1,   3, 12);
    m_homePanel->addExerciseItem("컴팩트 딥스 스테이션",":/new/prefix1/home/09.png",1,   3, 12);
    m_homePanel->addExerciseItem("시시 스쿼트 벤치",  ":/new/prefix1/home/010.png",1,   3, 12);
    m_homePanel->addExerciseItem("에어로빅 스텝박스",  ":/new/prefix1/home/011.png",1,   3, 12);
    m_homePanel->addExerciseItem("슬라이딩 디스크",    ":/new/prefix1/home/012.png",1,   3, 12);
}

// 헬스 리스트 UI
void widget::setupExerciseListUi()
{
    ui->Healt_Area->setWidgetResizable(true);

    QWidget* content = ui->Healt_Area->widget();
    if (!content) {
        content = new QWidget(ui->Healt_Area);
        ui->Healt_Area->setWidget(content);
    }

    auto root = qobject_cast<QVBoxLayout*>(content->layout());
    if (!root) {
        root = new QVBoxLayout(content);
        root->setContentsMargins(8,8,8,8);
        root->setSpacing(8);
    }

    // 검색바
    if (!m_searchEdit) {
        auto searchBar = new QWidget(content);
        auto sh = new QHBoxLayout(searchBar);
        sh->setContentsMargins(0,0,0,0);
        sh->setSpacing(6);

        auto lbl = new QLabel("검색", searchBar);
        m_searchEdit = new QLineEdit(searchBar);
        m_searchEdit->setPlaceholderText("운동명 검색(가슴,등,어깨,대퇴,복근,종아리)");

        m_clearBtn = new QToolButton(searchBar);
        m_clearBtn->setText("초기화");

        //선택 저장 버튼(헬스)
        m_saveBtn = new QToolButton(searchBar);
        m_saveBtn->setText("선택 저장");

        sh->addWidget(lbl);
        sh->addWidget(m_searchEdit, 1);
        sh->addWidget(m_clearBtn);
        sh->addWidget(m_saveBtn);

        root->addWidget(searchBar);

        connect(m_searchEdit, &QLineEdit::textChanged,
                this, &widget::filterExerciseItems);
        connect(m_clearBtn, &QToolButton::clicked, this, [this]{ m_searchEdit->clear(); });
        connect(m_saveBtn,  &QToolButton::clicked, this, [this]{
            if (saveSelectedFromContainer("health", m_exListContainer)) {
                QMessageBox::information(this, "저장", "헬스 선택 항목을 저장했습니다.");
            }
        });
    }

    // 리스트 컨테이너
    if (!m_exListContainer) {
        m_exListContainer = new QWidget(content);
        m_exListLayout    = new QVBoxLayout(m_exListContainer);
        m_exListLayout->setContentsMargins(0,0,0,0);
        m_exListLayout->setSpacing(10);
        m_exListLayout->setAlignment(Qt::AlignTop);
        root->addWidget(m_exListContainer, 1);
    }
}

void widget::filterExerciseItems(const QString& text)
{
    if (!m_exListContainer) return;
    const QString term = text.trimmed();

    const auto kids = m_exListContainer->findChildren<QWidget*>(
        QString(), Qt::FindDirectChildrenOnly);

    for (auto* w : kids) {
        auto* it = dynamic_cast<ExerciseItemWidget*>(w);
        if (!it) continue;
        const bool show = term.isEmpty()
                          || it->exerciseName().contains(term, Qt::CaseInsensitive);
        it->setVisible(show);
    }
}

void widget::addExerciseItem(const QString& name,
                             const QString& imagePath,
                             double weightKg,
                             int sets,
                             int repsPerSet)
{
    if (!m_exListLayout) setupExerciseListUi();
    auto* item = new ExerciseItemWidget(name, imagePath, weightKg, sets, repsPerSet, m_exListContainer);
    m_exListLayout->addWidget(item);
}


void widget::setupBodyweightListUi()
{

    ui->Body_Area->setWidgetResizable(true);

    QWidget* content = ui->Body_Area->widget();
    if (!content) {
        content = new QWidget(ui->Body_Area);
        ui->Body_Area->setWidget(content);
    }

    auto root = qobject_cast<QVBoxLayout*>(content->layout());
    if (!root) {
        root = new QVBoxLayout(content);
        root->setContentsMargins(8,8,8,8);
        root->setSpacing(8);
    }

    // 검색바
    if (!m_bwSearchEdit) {
        auto searchBar = new QWidget(content);
        auto sh = new QHBoxLayout(searchBar);
        sh->setContentsMargins(0,0,0,0);
        sh->setSpacing(6);

        auto lbl = new QLabel("검색", searchBar);
        m_bwSearchEdit = new QLineEdit(searchBar);
        m_bwSearchEdit->setPlaceholderText("맨몸운동 검색(푸쉬업,스쿼트,런지,플랭크...)");

        m_bwClearBtn = new QToolButton(searchBar);
        m_bwClearBtn->setText("초기화");

        // 선택 저장 버튼(맨몸)
        m_bwSaveBtn = new QToolButton(searchBar);
        m_bwSaveBtn->setText("선택 저장");

        sh->addWidget(lbl);
        sh->addWidget(m_bwSearchEdit, 1);
        sh->addWidget(m_bwClearBtn);
        sh->addWidget(m_bwSaveBtn);

        root->addWidget(searchBar);

        connect(m_bwSearchEdit, &QLineEdit::textChanged,
                this, &widget::filterBodyweightItems);
        connect(m_bwClearBtn, &QToolButton::clicked, this, [this]{ m_bwSearchEdit->clear(); });
        connect(m_bwSaveBtn,  &QToolButton::clicked, this, [this]{
            if (saveSelectedFromContainer("bodyweight", m_bwListContainer)) {
                QMessageBox::information(this, "저장", "맨몸운동 선택 항목을 저장했습니다.");
            }
        });
    }

    // 리스트 컨테이너
    if (!m_bwListContainer) {
        m_bwListContainer = new QWidget(content);
        m_bwListLayout    = new QVBoxLayout(m_bwListContainer);
        m_bwListLayout->setContentsMargins(0,0,0,0);
        m_bwListLayout->setSpacing(10);
        m_bwListLayout->setAlignment(Qt::AlignTop);
        root->addWidget(m_bwListContainer, 1);
    }
}

void widget::filterBodyweightItems(const QString& text)
{
    if (!m_bwListContainer) return;
    const QString term = text.trimmed();

    const auto kids = m_bwListContainer->findChildren<QWidget*>(
        QString(), Qt::FindDirectChildrenOnly);

    for (auto* w : kids) {
        auto* it = dynamic_cast<ExerciseItemWidget*>(w);
        if (!it) continue;
        const bool show = term.isEmpty()
                          || it->exerciseName().contains(term, Qt::CaseInsensitive);
        it->setVisible(show);
    }
}

void widget::addBodyweightItem(const QString& name,
                               const QString& imagePath,
                               int sets,
                               int repsPerSet)
{
    if (!m_bwListLayout) setupBodyweightListUi();
    // 맨몸은 weight=0.0, withWeight=false
    auto* item = new ExerciseItemWidget(
        name, imagePath, 0.0, sets, repsPerSet, m_bwListContainer, /*withWeight=*/false
        );
    m_bwListLayout->addWidget(item);
}

void widget::create_id_button()
{
    connect(ui->signUpBtn, &QPushButton::clicked, this, [this]{
        ui->stackedWidget->setCurrentIndex(1);
    });

    ui->comboBox->clear();
    ui->comboBox->addItem("남","M");
    ui->comboBox->addItem("여","F");
    ui->comboBox->setPlaceholderText("성별");
    ui->comboBox->setCurrentIndex(-1);

    ui->comboBox_2->clear();
    ui->comboBox_2->addItem("운동경력 유","1");
    ui->comboBox_2->addItem("운동경력 무","2");
    ui->comboBox_2->setPlaceholderText("운동 경력 유무");
    ui->comboBox_2->setCurrentIndex(-1);

    ui->comboBox_3->clear();
    for (int h = 140; h <= 210; ++h)
        ui->comboBox_3->addItem(QString::number(h) + " cm", h);
    ui->comboBox_3->setPlaceholderText("키");
    ui->comboBox_3->setCurrentIndex(-1);

    ui->comboBox_4->clear();
    for (int w = 35; w <= 150; ++w)
        ui->comboBox_4->addItem(QString::number(w) + " kg", w);
    ui->comboBox_4->setPlaceholderText("몸무게");
    ui->comboBox_4->setCurrentIndex(-1);
}

void widget::login_button()
{
    connect(ui->idCheckBtn,&QPushButton::clicked,this,[this]{
        if(id_Bt_clicked()){
            ui->stackedWidget->setCurrentIndex(3);
        }
    });
}

void widget::create_id_succese_button()
{
    connect(ui->signupSubmitBtn,&QPushButton::clicked,this,[this]{
        if(createUser()){
            ui->stackedWidget->setCurrentIndex(0);
        }
    });
}

void widget::return_page_button()
{
    connect(ui->pushButton_2,&QPushButton::clicked,this,[this]{
        ui->stackedWidget->setCurrentIndex(0);
    });
    connect(ui->pwback,&QPushButton::clicked,this,[this]{
        ui->stackedWidget->setCurrentIndex(0);
    });
}

void widget::pw_change_button()
{
    connect(ui->pwChangeBtn,&QPushButton::clicked, this, [this]{
        ui->stackedWidget->setCurrentIndex(2);
    });
}

void widget::out_button()
{
    connect(ui->logout_button,&QPushButton::clicked, this, [this]{
        ui->idEdit->clear();
        ui->pwEdit->clear();
        m_currentUserEmail.clear();
        ui->stackedWidget->setCurrentIndex(0);
    });
}

void widget::ChEmailButton()
{
    connect(ui->chEmail,&QPushButton::clicked,this,[this]{
        if(email_check_button()){
            ui->stackedWidget->setCurrentIndex(2);
        }
    });
}

void widget::pwcha_button()
{
    connect(ui->pushButton_6,&QPushButton::clicked,this,[this]{
        if(pwchange_check()){
            ui->stackedWidget->setCurrentIndex(0);
        }
    });
}

void widget::HOME_button()
{
    auto bind = [this]{ goHome(); };
    connect(ui->h1,&QPushButton::clicked,this,bind);
    connect(ui->a1,&QPushButton::clicked,this,bind);
    connect(ui->b1,&QPushButton::clicked,this,bind);
    connect(ui->c1,&QPushButton::clicked,this,bind);
    connect(ui->d1,&QPushButton::clicked,this,bind);
    connect(ui->e1,&QPushButton::clicked,this,bind);
}

void widget::goHome()
{
    ui->stackedWidget->setCurrentIndex(3); // HOME 페이지
    refreshHomePanels();
}

void widget::HEALTH_button()
{
    connect(ui->h2,&QPushButton::clicked,this,[this]{ ui->stackedWidget->setCurrentIndex(4); });
    connect(ui->a2,&QPushButton::clicked,this,[this]{ ui->stackedWidget->setCurrentIndex(4); });
    connect(ui->b2,&QPushButton::clicked,this,[this]{ ui->stackedWidget->setCurrentIndex(4); });
    connect(ui->c2,&QPushButton::clicked,this,[this]{ ui->stackedWidget->setCurrentIndex(4); });
    connect(ui->d2,&QPushButton::clicked,this,[this]{ ui->stackedWidget->setCurrentIndex(4); });
    connect(ui->e2,&QPushButton::clicked,this,[this]{ ui->stackedWidget->setCurrentIndex(4); });
}

void widget::HOMETRAINING_button()
{
    connect(ui->h3,&QPushButton::clicked,this,[this]{ ui->stackedWidget->setCurrentIndex(5); });
    connect(ui->a3,&QPushButton::clicked,this,[this]{ ui->stackedWidget->setCurrentIndex(5); });
    connect(ui->b3,&QPushButton::clicked,this,[this]{ ui->stackedWidget->setCurrentIndex(5); });
    connect(ui->c3,&QPushButton::clicked,this,[this]{ ui->stackedWidget->setCurrentIndex(5); });
    connect(ui->d3,&QPushButton::clicked,this,[this]{ ui->stackedWidget->setCurrentIndex(5); });
    connect(ui->e3,&QPushButton::clicked,this,[this]{ ui->stackedWidget->setCurrentIndex(5); });
}

void widget::BODYWEIGHT_button()
{
    connect(ui->h4,&QPushButton::clicked,this,[this]{ ui->stackedWidget->setCurrentIndex(6); });
    connect(ui->a4,&QPushButton::clicked,this,[this]{ ui->stackedWidget->setCurrentIndex(6); });
    connect(ui->b4,&QPushButton::clicked,this,[this]{ ui->stackedWidget->setCurrentIndex(6); });
    connect(ui->c4,&QPushButton::clicked,this,[this]{ ui->stackedWidget->setCurrentIndex(6); });
    connect(ui->d4,&QPushButton::clicked,this,[this]{ ui->stackedWidget->setCurrentIndex(6); });
    connect(ui->e4,&QPushButton::clicked,this,[this]{ ui->stackedWidget->setCurrentIndex(6); });
}

void widget::WORKOUTSTATS_button()
{
    auto goStats = [this]{
        ui->stackedWidget->setCurrentIndex(7);
        refreshWorkoutStats();
    };
    connect(ui->h5,&QPushButton::clicked,this,goStats);
    connect(ui->a5,&QPushButton::clicked,this,goStats);
    connect(ui->b5,&QPushButton::clicked,this,goStats);
    connect(ui->c5,&QPushButton::clicked,this,goStats);
    connect(ui->d5,&QPushButton::clicked,this,goStats);
    connect(ui->e5,&QPushButton::clicked,this,goStats);
}

void widget::PTCHATINGROOM_button()
{
    auto go = [this]{
        ui->stackedWidget->setCurrentIndex(8);
        ptEnterRoom();
    };
    connect(ui->h6,&QPushButton::clicked,this,go);
    connect(ui->a6,&QPushButton::clicked,this,go);
    connect(ui->b6,&QPushButton::clicked,this,go);
    connect(ui->c6,&QPushButton::clicked,this,go);
    connect(ui->d6,&QPushButton::clicked,this,go);
    connect(ui->e6,&QPushButton::clicked,this,go);
}

void widget::mybt()
{
    connect(ui->mybutton, &QPushButton::clicked, this, [this]{
        ui->stackedWidget->setCurrentIndex(9);   // '나의 정보' 페이지 인덱스
        loadMyInfoPanel();
    });
}


void widget::back_bt()
{
    connect(ui->back_bt,&QPushButton::clicked,this,[this]{ ui->stackedWidget->setCurrentIndex(3); });
}

void widget::pw_show_button()
{
    connect(ui->pwToggleBtn,&QPushButton::clicked,this,[this]
            {
        ui->pwEdit->setEchoMode(ui->pwEdit->echoMode()==QLineEdit::Password
                                    ? QLineEdit::Normal : QLineEdit::Password);
    });
}

void widget::double_ch_id()
{
    connect(ui->double_check_id,&QPushButton::clicked,this,[this]{
        const QString email = ui->signupEmailEdit->text().trimmed();

        if(email.isEmpty()){
            QMessageBox::warning(this, "알림", "아이디를 입력하세요.");
            return;
        }

        auto isEmail = [](const QString& s)->bool{
            if (s.isEmpty() || s.size() > 254) return false;
            int at = s.indexOf('@');              if (at <= 0) return false;
            int dot = s.indexOf('.', at + 1);     if (dot <= at + 1) return false;
            if (dot == s.size() - 1) return false;
            return true;
        };
        if (!isEmail(email)) {
            QMessageBox::warning(this, "알림", "이메일 형식을 올바르게 입력하세요.");
            ui->signupEmailEdit->setFocus();
            return;
        }

        if (!db.isOpen() && !openDb()) {
            QMessageBox::warning(this, QStringLiteral("DB 오류"),
                                 QStringLiteral("데이터베이스 연결에 실패했습니다."));
            return;
        }

        QSqlQuery q(db);
        q.prepare("SELECT COUNT(*) FROM users WHERE email = ?");
        q.addBindValue(email);
        if (!q.exec()) {
            QMessageBox::warning(this, "DB 오류", "쿼리 실패: " + q.lastError().text());
            return;
        }

        int cnt = 0;
        if (q.next()) cnt = q.value(0).toInt();

        if (cnt == 0) {
            m_isEmailChecked   = true;
            m_emailCheckedValue = email;
            QMessageBox::information(this, "중복 확인", "사용 가능한 이메일입니다.");
            ui->double_check_id->setText("사용가능");
            ui->double_check_id->setEnabled(false); // 이메일을 바꾸면 자동으로 다시 켜줌(아래 textChanged에서)
        } else {
            m_isEmailChecked   = false;
            m_emailCheckedValue.clear();
            QMessageBox::warning(this, "중복 확인", "이미 사용 중인 이메일입니다.");
            ui->signupEmailEdit->setFocus();
            ui->signupEmailEdit->selectAll();
        }
    });

    connect(ui->signupEmailEdit, &QLineEdit::textChanged, this, [this]{
        m_isEmailChecked = false;
        m_emailCheckedValue.clear();
        ui->double_check_id->setEnabled(true);
        ui->double_check_id->setText("중복확인");
    });
}

bool widget::openDb()
{
    if (QSqlDatabase::contains("qt_auth_app"))
        db = QSqlDatabase::database("qt_auth_app");
    else{
        db = QSqlDatabase::addDatabase("QMYSQL","qt_auth_app");
        db.setHostName("127.0.0.1");
        db.setDatabaseName("qt_auth_app");
        db.setUserName("user1");
        db.setPassword("1234");
        db.setPort(3306);
    }

    if(!db.open()){
        qWarning()<<"DB error: "<<db.lastError().text();
        return false;
    }
    return true;
}

void widget::ensureTables()
{
    if(!db.isOpen()) return;

    // 선택 운동 기록 테이블
    QSqlQuery q(db);
    const char* sql =
        "CREATE TABLE IF NOT EXISTS exercise_record ("
        "  id BIGINT AUTO_INCREMENT PRIMARY KEY,"
        "  user_email VARCHAR(254) NOT NULL,"
        "  category ENUM('health','bodyweight','home') NOT NULL,"
        "  exercise_name VARCHAR(100) NOT NULL,"
        "  weightKg DOUBLE NULL,"
        "  sets INT NOT NULL,"
        "  reps INT NOT NULL,"
        "  image_path VARCHAR(255) NULL,"
        "  created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;";

    QSqlQuery q2(db);
    const char* sql2 =
        "CREATE TABLE IF NOT EXISTS exercise_time_log ("
        "  id BIGINT AUTO_INCREMENT PRIMARY KEY,"
        "  user_email VARCHAR(254) NOT NULL,"
        "  exercise_name VARCHAR(100) NOT NULL,"
        "  planned_seconds INT NOT NULL,"
        "  actual_seconds INT NOT NULL,"
        "  started_at DATETIME NOT NULL,"
        "  ended_at   DATETIME NOT NULL,"
        "  created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;";

    // 2-1) 체중 기록(선택) 테이블
    {
        QSqlQuery q(db);
        const char* sql =
            "CREATE TABLE IF NOT EXISTS weight_log ("
            "  id BIGINT AUTO_INCREMENT PRIMARY KEY,"
            "  user_email VARCHAR(254) NOT NULL,"
            "  logged_at DATE NOT NULL,"
            "  weight DOUBLE NOT NULL,"
            "  created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP"
            ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;";
        if(!q.exec(sql)) qWarning() << "ensureTables() weight_log:" << q.lastError().text();
        // 3) 채팅 로그
        {
            QSqlQuery q(db);
            const char* sql =
                "CREATE TABLE IF NOT EXISTS chat_log ("
                " id BIGINT AUTO_INCREMENT PRIMARY KEY,"
                " user_email  VARCHAR(254) NOT NULL,"
                " partner_id  VARCHAR(254) NOT NULL,"
                " sender ENUM('me','partner') NOT NULL,"
                " text   TEXT NOT NULL,"
                " sent_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,"
                " INDEX idx_chat(user_email, partner_id, sent_at)"
                ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;";
            if(!q.exec(sql)) qWarning() << "ensureTables() chat_log:" << q.lastError().text();

        }
    }

    // 2-2) users 테이블에 목표체중 컬럼(없으면) 추가
    {
        QSqlQuery q(db);
        // MySQL 8 이상이면 IF NOT EXISTS 가능. 버전 몰라도 그냥 시도하고 'duplicate column'이면 무시.
        if(!q.exec("ALTER TABLE users ADD COLUMN target_weight DOUBLE NULL")) {
            // 1060: Duplicate column name
            // qWarning() << "ALTER users add target_weight:" << q.lastError().text();
        }
    }

    if(!q.exec(sql)){
        qWarning() << "ensureTables() error:" << q.lastError().text();
    }

    if(!q2.exec(sql2)){
        qWarning() << "ensureTables() time_log error:" << q2.lastError().text();
    }
}

bool widget::id_Bt_clicked()
{
    const QString email = ui->idEdit->text().trimmed();
    const QString pw = ui->pwEdit->text();

    if(email.isEmpty()||pw.isEmpty()){
        QMessageBox::information(this,"입력 확인","아이디랑/비밀번호를 입력해주세요.");
        return false;
    }

    const bool ok = check_id(email, pw);
    if (ok) {
        m_currentUserEmail = email;
        QMessageBox::information(this, "로그인", "로그인 성공!!");
        refreshHomePanels();
    } else {
        QMessageBox::warning(this, "입력 확인", "아이디 또는 비밀번호 확인해주세요.");
    }
    return ok;
}

bool widget::check_id(const QString& email, const QString& pw)
{
    if(!db.isOpen()&&!openDb()){
        return false;
    }

    QSqlQuery q(db);
    q.prepare("SELECT 1 FROM users WHERE email = ? AND pw = ? AND disabled = 0 LIMIT 1");
    q.addBindValue(email);
    q.addBindValue(pw);

    if (!q.exec()) {
        qWarning() << "login query error:" << q.lastError().text();
        return false;
    }
    return q.next();
}

bool widget::createUser()
{
    const QString email = ui->signupEmailEdit->text().trimmed();
    const QString pw1 = ui->signupPw1Edit->text();
    const QString pw2 = ui->signupPw2Edit->text();
    const QString name = ui->signupNameEdit->text().trimmed();

    auto Check_Email = [](const QString& s)->bool{
        if(s.isEmpty()||s.size()>254) return false;
        int at = s.indexOf('@'); if(at<=0) return false;
        int dot = s.indexOf('.',at+1); if(dot<=at+1) return false;
        if(dot == s.size()-1) return false;
        return true;
    };

    if (!Check_Email(email)) {
        QMessageBox::information(this, "입력 확인", "이메일 형식을 확인하세요.");
        ui->signupEmailEdit->setFocus();
        return false;
    }
    if(pw1.size() < 8){
        QMessageBox::information(this,"입력 확인","비밀번호는 8자리 이상으로 입력하시오.");
        return false;
    }
    if(pw1 != pw2){
        QMessageBox::information(this,"입력 확인","비밀번호가 일치하지 않습니다.");
        return false;
    }
    if(ui->comboBox->currentIndex()<0){
        QMessageBox::information(this,"입력 확인","남/여를 선택하시오.");
        ui->comboBox->setFocus();
        return false;
    }
    const QString gender = ui->comboBox->currentData().toString();

    const QString birth = ui->signupBirthEdit->text().trimmed();
    const QString phone = ui->signupPhoneEdit->text().trimmed();

    if(name.isEmpty()){
        QMessageBox::information(this,"입력 확인","이름을 채워주세요.");
        return false;
    }
    if(birth.size()!=8){
        QMessageBox::information(this,"입력 확인","생년월일 8자를 채워주세요");
        return false;
    }
    if(phone.isEmpty()){
        QMessageBox::information(this,"입력 확인","핸드폰번호를 입력해주시오.");
        return false;
    }
    if(ui->comboBox_3->currentIndex()<0){
        QMessageBox::information(this,"입력 확인","키를 선택하시오.");
        ui->comboBox_3->setFocus();
        return false;
    }
    const int height = ui->comboBox_3->currentData().toInt();

    if(ui->comboBox_4->currentIndex()<0){
        QMessageBox::information(this,"입력 확인","몸무게를 선택하시오.");
        ui->comboBox_4->setFocus();
        return false;
    }
    const int weight = ui->comboBox_4->currentData().toInt();

    if(ui->comboBox_2->currentIndex()<0){
        QMessageBox::information(this,"입력 확인","유/무를 선택하시오.");
        ui->comboBox_2->setFocus();
        return false;
    }

    if (!m_isEmailChecked || ui->signupEmailEdit->text().trimmed() != m_emailCheckedValue) {
        QMessageBox::information(this, "입력 확인", "이메일 중복확인을 먼저 해주세요.");
        return false;
    }
    const int exFlag = ui->comboBox_2->currentData().toInt();

    const bool pain_neck     = ui->chkNeck->isChecked();
    const bool pain_back     = ui->chkBack->isChecked();
    const bool pain_arm      = ui->chkArm->isChecked();
    const bool pain_leg      = ui->chkLeg->isChecked();
    const bool pain_shoulder = ui->chkShoulder->isChecked();
    const bool pain_pelvis   = ui->chkPelvis->isChecked();

    QSqlQuery q(db);
    q.prepare("INSERT INTO users(email,pw,name,gender,birth,phone,height,weight,ex_flag,"
              "pain_neck,pain_back,pain_arm,pain_leg,pain_shoulder,pain_pelvis)"
              " VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)");
    q.addBindValue(email);
    q.addBindValue(pw1);
    q.addBindValue(name);
    q.addBindValue(gender);
    q.addBindValue(birth);
    q.addBindValue(phone);
    q.addBindValue(height);
    q.addBindValue(weight);
    q.addBindValue(exFlag);
    q.addBindValue(pain_neck ? 1:0);
    q.addBindValue(pain_back ? 1:0);
    q.addBindValue(pain_arm ? 1:0);
    q.addBindValue(pain_leg ? 1:0);
    q.addBindValue(pain_shoulder ? 1:0);
    q.addBindValue(pain_pelvis ? 1:0);

    if(!q.exec()){
        qWarning()<<"INSERT fail:"<<q.lastError().text();
        QMessageBox::warning(this,"회원가입","저장 중 오류가 발생했습니다.");
        return false;
    }
    return true;
}

bool widget::pw_change(const QString& email, const QString& currentPw, const QString& newPw)
{
    if(!db.isOpen()&&!openDb()){
        return false;
    }

    QSqlQuery q(db);
    q.prepare("UPDATE users SET pw = ? WHERE email = ? AND pw = ? AND disabled = 0");
    q.addBindValue(newPw);
    q.addBindValue(email);
    q.addBindValue(currentPw);

    if (!q.exec()) {
        qWarning() << "pw update error:" << q.lastError().text();
        return false;
    }
    return (q.numRowsAffected() == 1);
}

bool widget::pwchange_check()
{
    const QString email = ui->curEmailEdit->text().trimmed();
    const QString cur   = ui->curPwEdit->text().trimmed();
    const QString n1    = ui->newPw1Edit->text().trimmed();
    const QString n2    = ui->newPw2Edit->text().trimmed();

    if(email.isEmpty()||cur.isEmpty()||n1.isEmpty()||n2.isEmpty()){
        QMessageBox::warning(this,"경고","빈칸을 있습니다.");
        return false;
    }
    if(n1 != n2){
        QMessageBox::warning(this,"경고","변경할 비밀번호랑 확인 비밀번호랑 일치하지 않습니다.");
        return false;
    }
    if(n1.size()<8){
        QMessageBox::warning(this,"경고","비밀번호 8자리 이상이어야 합니다.");
        return false;
    }

    const bool ok = pw_change(email,cur,n1);
    if (ok) {
        QMessageBox::information(this, "변경", "비밀번호 변경 완료!!");
        ui->curPwEdit->clear();
        ui->newPw1Edit->clear();
        ui->newPw2Edit->clear();
    } else {
        QMessageBox::warning(this, "입력 확인", "현재 비밀번호가 일치하지 않습니다.");
    }
    return ok;
}

bool widget::email_check_in(const QString& email)
{
    if(!db.isOpen()&&!openDb()){
        return false;
    }

    QSqlQuery q(db);
    q.prepare("SELECT 1 FROM users WHERE   email = ? AND disabled = 0 LIMIT 1");
    q.addBindValue(email);

    if (!q.exec()) {
        qWarning() << "login check error:" << q.lastError().text();
        return false;
    }
    return q.next();
}

bool widget::email_check_button()
{
    const QString email = ui->curEmailEdit->text().trimmed();

    if(email.isEmpty())
    {
        QMessageBox::warning(this,"경고","빈칸을 있습니다.");
        return false;
    }

    const bool ok = email_check_in(email);
    if (ok) {
        QMessageBox::information(this, "확인", "이메일 확인했습니다.");
        ui->curEmailEdit->clear();
    } else {
        QMessageBox::warning(this, "경고", "존재하지 않은 아이디입니다.");
    }
    return ok;
}

bool widget::saveSelectedFromContainer(const QString& category, QWidget* container)
{
    if (!container) {
        QMessageBox::warning(this, "저장", "컨테이너가 없습니다.");
        return false;
    }
    if (m_currentUserEmail.isEmpty()) {
        QMessageBox::warning(this, "저장", "로그인 후 이용해주세요.");
        return false;
    }
    if(!db.isOpen() && !openDb()){
        QMessageBox::warning(this, "저장", "DB 연결 실패.");
        return false;
    }

    const auto kids = container->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
    int saved = 0;

    for (auto* w : kids) {
        auto* it = dynamic_cast<ExerciseItemWidget*>(w);
        if (!it || !it->isSelected()) continue;

        QSqlQuery q(db);
        q.prepare("INSERT INTO exercise_record(user_email, category, exercise_name, weightKg, sets, reps, image_path) "
                  "VALUES(?,?,?,?,?,?,?)");
        q.addBindValue(m_currentUserEmail);
        q.addBindValue(category);
        q.addBindValue(it->exerciseName());
        q.addBindValue(it->weight());
        q.addBindValue(it->sets());
        q.addBindValue(it->reps());
        q.addBindValue(QVariant(QVariant::String));

        if(!q.exec()){
            qWarning() << "saveSelected error:" << q.lastError().text();
        } else {
            ++saved;
        }
    }

    if (saved == 0) {
        QMessageBox::information(this, "저장", "체크된 항목이 없습니다.");
        return false;
    }
    return true;
}

// HOME 스크롤에리어에 "추천 운동" + "내 리스트/타이머" 두 패널 그릇 만들기
void widget::setupHomeDashboardUi()
{
    // 디자이너에 존재하는 HOME용 스크롤에리어 이름이 "scrollArea" 라고 가정 (스크린샷 기준)
    ui->scrollArea->setWidgetResizable(true);

    m_homeScrollContent = ui->scrollArea->widget();
    if (!m_homeScrollContent) {
        m_homeScrollContent = new QWidget(ui->scrollArea);
        ui->scrollArea->setWidget(m_homeScrollContent);
    }
    m_homeScrollLayout = qobject_cast<QVBoxLayout*>(m_homeScrollContent->layout());
    if (!m_homeScrollLayout) {
        m_homeScrollLayout = new QVBoxLayout(m_homeScrollContent);
        m_homeScrollLayout->setContentsMargins(10,10,10,10);
        m_homeScrollLayout->setSpacing(12);
    }

    // ── [추천 운동] 패널 ─────────────────────────────────────────
    if (!m_recoPanel) {
        m_recoPanel = new QFrame(m_homeScrollContent);
        m_recoPanel->setStyleSheet("QFrame{background:#1f1f1f;border:1px solid #444;border-radius:10px;}");
        auto v = new QVBoxLayout(m_recoPanel);
        v->setContentsMargins(10,10,10,10);
        v->setSpacing(8);

        // 제목줄
        auto titleRow = new QHBoxLayout;
        auto titleLbl = new QLabel("추천 운동", m_recoPanel);
        titleLbl->setStyleSheet("font-size:18px;font-weight:700;");
        m_recoSaveBtn = new QToolButton(m_recoPanel);
        m_recoSaveBtn->setText("선택 저장");
        titleRow->addWidget(titleLbl);
        titleRow->addStretch();
        titleRow->addWidget(m_recoSaveBtn);

        v->addLayout(titleRow);

        // 리스트 컨테이너
        m_recoListContainer = new QWidget(m_recoPanel);
        auto listLay = new QVBoxLayout(m_recoListContainer);
        listLay->setContentsMargins(0,0,0,0);
        listLay->setSpacing(8);
        listLay->setAlignment(Qt::AlignTop);
        v->addWidget(m_recoListContainer);

        m_homeScrollLayout->addWidget(m_recoPanel);

        // 저장 버튼: 카테고리 혼합 저장
        connect(m_recoSaveBtn, &QToolButton::clicked, this, [this]{
            if (saveSelectedFromContainerMixed(m_recoListContainer)) {
                QMessageBox::information(this, "저장", "추천 운동에서 선택한 항목을 저장했습니다.");
                refreshMySelectedList();
            }
        });
    }

    // ── [내 선택 리스트 + 타이머] 패널 ────────────────────────────
    if (!m_myListPanel) {
        m_myListPanel = new QFrame(m_homeScrollContent);
        m_myListPanel->setStyleSheet("QFrame{background:#1f1f1f;border:1px solid #444;border-radius:10px;}");
        auto v = new QVBoxLayout(m_myListPanel);
        v->setContentsMargins(10,10,10,10);
        v->setSpacing(8);

        auto titleRow = new QHBoxLayout;
        auto titleLbl = new QLabel("내가 선택한 운동 리스트 + 타이머", m_myListPanel);
        titleLbl->setStyleSheet("font-size:18px;font-weight:700;");
        auto refreshBtn = new QToolButton(m_myListPanel);
        refreshBtn->setText("새로고침");
        titleRow->addWidget(titleLbl);
        titleRow->addStretch();
        titleRow->addWidget(refreshBtn);
        v->addLayout(titleRow);

        m_myListContainer = new QWidget(m_myListPanel);
        auto listLay = new QVBoxLayout(m_myListContainer);
        listLay->setContentsMargins(0,0,0,0);
        listLay->setSpacing(8);
        listLay->setAlignment(Qt::AlignTop);
        v->addWidget(m_myListContainer);

        m_homeScrollLayout->addWidget(m_myListPanel);

        connect(refreshBtn, &QToolButton::clicked, this, [this]{ refreshMySelectedList(); });
    }

    m_homeScrollLayout->addStretch(1);
}

// HOME 들어갈 때 두 패널 갱신
void widget::refreshHomePanels()
{
    refreshRecommendations();
    refreshMySelectedList();
}

// 추천 운동 패널 채우기: 회원의 pain_* 컬럼을 읽어 간단 룰로 추천 구성
void widget::refreshRecommendations()
{
    if (!m_recoListContainer) return;

    // 자식 정리
    for (auto* w : m_recoListContainer->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly)) {
        w->deleteLater();
    }

    if (m_currentUserEmail.isEmpty()) {
        auto info = new QLabel("로그인 후 추천 운동을 볼 수 있습니다.", m_recoListContainer);
        info->setAlignment(Qt::AlignCenter);
        auto lay = qobject_cast<QVBoxLayout*>(m_recoListContainer->layout());
        lay->addWidget(info);
        return;
    }

    // 사용자 pain_* 조회
    bool pain_neck=false, pain_back=false, pain_arm=false, pain_leg=false, pain_shoulder=false, pain_pelvis=false;
    {
        QSqlQuery q(db);
        q.prepare("SELECT pain_neck,pain_back,pain_arm,pain_leg,pain_shoulder,pain_pelvis "
                  "FROM users WHERE email=? LIMIT 1");
        q.addBindValue(m_currentUserEmail);
        if (q.exec() && q.next()) {
            pain_neck     = q.value(0).toInt();
            pain_back     = q.value(1).toInt();
            pain_arm      = q.value(2).toInt();
            pain_leg      = q.value(3).toInt();
            pain_shoulder = q.value(4).toInt();
            pain_pelvis   = q.value(5).toInt();
        }
    }

    // 간단한 추천 룰: 통증 부위가 있으면 비교적 안전/기구 위주 + 코어/맨몸 포함
    struct Rec { QString cat, name, img; double w; int sets; int reps; bool withW; };
    QVector<Rec> recs;

    auto add = [&](const Rec& r){
        // 중복 방지
        for (auto& x: recs) if (x.name==r.name && x.cat==r.cat) return;
        recs.push_back(r);
    };

    // 기본 추천(공통)
    add({"health", "[가슴] 체스트 프레스",           ":/new/prefix1/health/444.png", 40, 3, 12, true});
    add({"health", "[등] 시티드 로우",              ":/new/prefix1/health/111.png", 35, 3, 12, true});
    add({"health", "[대퇴] 레그 프레스",             ":/new/prefix1/health/36.png",  80, 4, 10, true});
    add({"bodyweight", "[맨몸] 플랭크",              ":/new/prefix1/body/003.png",    0, 4, 30, false});
    add({"bodyweight", "[맨몸] 스쿼트",              ":/new/prefix1/body/005.png",    0, 4, 15, false});
    add({"home", "세라밴드",                         ":/new/prefix1/home/02.png",     0, 3, 15, false});

    // 통증별 보수적 추가
    if (pain_back || pain_pelvis) {
        add({"health", "[등] 케이블 풀오버",        ":/new/prefix1/health/11.png", 25, 3, 12, true});
        add({"bodyweight", "[맨몸] 버드독(대체: 사이드 플랭크)", ":/new/prefix1/body/0010.png",0, 3, 20, false});
    }
    if (pain_neck || pain_shoulder) {
        add({"health", "[어깨] 사이드 레터럴 레이즈",":/new/prefix1/health/27.png",  4, 3, 12, true});
    }
    if (pain_arm) {
        add({"health", "[이두] 암 컬",               ":/new/prefix1/health/41.png",  6, 3, 12, true});
    }
    if (pain_leg) {
        add({"health", "[대퇴] 레그 익스텐션",        ":/new/prefix1/health/33.png", 25, 3, 12, true});
        add({"bodyweight","[맨몸] 런지",             ":/new/prefix1/body/006.png",   0, 3, 12, false});
    }

    // 그리기
    auto lay = qobject_cast<QVBoxLayout*>(m_recoListContainer->layout());
    for (const auto& r : recs) {
        auto* item = new ExerciseItemWidget(r.name, r.img, r.w, r.sets, r.reps, m_recoListContainer, r.withW);
        item->setProperty("category",   r.cat); // 혼합 저장용
        item->setProperty("image_path", r.img);
        lay->addWidget(item);
    }
}

// 추천 패널에서(카테고리 섞여 있음) 체크 항목 저장
bool widget::saveSelectedFromContainerMixed(QWidget* container)
{
    if (!container) return false;
    if (m_currentUserEmail.isEmpty()) {
        QMessageBox::warning(this, "저장", "로그인 후 이용해주세요.");
        return false;
    }
    if (!db.isOpen() && !openDb()) {
        QMessageBox::warning(this, "저장", "DB 연결 실패.");
        return false;
    }

    int saved = 0;
    const auto kids = container->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
    for (auto* w : kids) {
        auto* it = dynamic_cast<ExerciseItemWidget*>(w);
        if (!it || !it->isSelected()) continue;

        const QString cat = it->property("category").toString().isEmpty()
                                ? QStringLiteral("health")
                                : it->property("category").toString();
        const QString img = it->property("image_path").toString();

        QSqlQuery q(db);
        q.prepare("INSERT INTO exercise_record(user_email, category, exercise_name, weightKg, sets, reps, image_path) "
                  "VALUES(?,?,?,?,?,?,?)");
        q.addBindValue(m_currentUserEmail);
        q.addBindValue(cat);
        q.addBindValue(it->exerciseName());
        q.addBindValue(it->weight());
        q.addBindValue(it->sets());
        q.addBindValue(it->reps());
        q.addBindValue(img.isEmpty() ? QVariant(QVariant::String) : QVariant(img));
        if (q.exec()) ++saved;
    }

    if (saved == 0) {
        QMessageBox::information(this, "저장", "체크된 항목이 없습니다.");
        return false;
    }
    return true;
}

void widget::refreshMySelectedList()
{
    if (!m_myListContainer) return;

    // 자식 정리
    for (auto* w : m_myListContainer->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly)) {
        w->deleteLater();
    }

    if (m_currentUserEmail.isEmpty()) {
        auto info = new QLabel("로그인 후 내 운동 리스트를 볼 수 있습니다.", m_myListContainer);
        info->setAlignment(Qt::AlignCenter);
        auto lay = qobject_cast<QVBoxLayout*>(m_myListContainer->layout());
        lay->addWidget(info);
        return;
    }
    if (!db.isOpen() && !openDb()) return;

    QSqlQuery q(db);
    // 가장 최근에 저장한 순으로 100개까지 표시
    q.prepare("SELECT exercise_name, weightKg, sets, reps, category "
              "FROM exercise_record WHERE user_email=? "
              "ORDER BY created_at DESC LIMIT 100");
    q.addBindValue(m_currentUserEmail);

    auto lay = qobject_cast<QVBoxLayout*>(m_myListContainer->layout());

    if (!q.exec()) {
        auto err = new QLabel("불러오기 실패: " + q.lastError().text(), m_myListContainer);
        lay->addWidget(err);
        return;
    }

    while (q.next()) {
        const QString exName = q.value(0).toString();
        const double  w      = q.value(1).toDouble();
        const int     sets   = q.value(2).toInt();
        const int     reps   = q.value(3).toInt();
        const QString cat    = q.value(4).toString();

        // 행 헤더(간략 정보)
        auto head = new QLabel(QString("%1  [%2]  %3kg x %4세트 x %5개")
                                   .arg(exName).arg(cat).arg(w,0,'f',1).arg(sets).arg(reps), m_myListContainer);
        head->setStyleSheet("color:#bbb;");
        lay->addWidget(head);

        // 타이머 행
        auto saver = [this, exName](int planned, int actual, const QDateTime& st, const QDateTime& en){
            if (!db.isOpen() && !openDb()) return;
            QSqlQuery i(db);
            i.prepare("INSERT INTO exercise_time_log(user_email, exercise_name, planned_seconds, actual_seconds, started_at, ended_at) "
                      "VALUES(?,?,?,?,?,?)");
            i.addBindValue(m_currentUserEmail);
            i.addBindValue(exName);
            i.addBindValue(planned);
            i.addBindValue(actual);
            i.addBindValue(st);
            i.addBindValue(en);
            if (!i.exec()) {
                qWarning() << "time_log insert error:" << i.lastError().text();
            }
        };

        auto row = new TimerRow(exName, saver, m_myListContainer);
        lay->addWidget(row);
    }

    if (lay->count() == 0) {
        lay->addWidget(new QLabel("저장된 운동이 없습니다. 먼저 운동을 선택·저장하세요.", m_myListContainer));
    }
}

void widget::loadMyInfoPanel()
{
    if (m_currentUserEmail.isEmpty()) {
        QMessageBox::information(this, "안내", "로그인 후 이용해주세요.");
        return;
    }
    if (!db.isOpen() && !openDb()) return;

    if (!m_weightChartView) {
        // 차트 뷰(최소높이 설정 "절대 금지")
        m_weightChartView = new QChartView(new QChart(), this);
        m_weightChartView->setRenderHint(QPainter::Antialiasing);
        m_weightChartView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        m_weightChartView->setMaximumHeight(240);

        // 차트를 담을 고정 높이 컨테이너: 창 높이를 밀어올리지 않음
        auto chartBox = new QWidget(this);
        chartBox->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        chartBox->setFixedHeight(240);                      // 필요시 220~280 사이로만 조절

        auto v = new QVBoxLayout(chartBox);
        v->setContentsMargins(0,0,0,0);
        v->setSpacing(6);

        auto title = new QLabel("다이어트 그래프", chartBox);
        title->setStyleSheet("font-weight:600;");

        v->addWidget(title);
        v->addWidget(m_weightChartView, 1);

        // 오른쪽 칸에 chartBox 삽입(창은 그대로, 내부에서만 스케일)
        ui->horizontalLayout_11->addWidget(chartBox, 1);
        ui->horizontalLayout_11->setStretch(0, 0);
        ui->horizontalLayout_11->setStretch(1, 1);
    }


    // 1) 회원 정보 읽기
    QString name; double height = 0.0, weight = 0.0, target = 0.0;
    {
        QSqlQuery q(db);
        q.prepare("SELECT name, height, weight, IFNULL(target_weight,0) "
                  "FROM users WHERE email=? LIMIT 1");
        q.addBindValue(m_currentUserEmail);
        if (q.exec() && q.next()) {
            name   = q.value(0).toString();
            height = q.value(1).toDouble();
            weight = q.value(2).toDouble();
            target = q.value(3).toDouble();
        } else {
            QMessageBox::warning(this, "오류", "사용자 정보를 불러오지 못했습니다.");
            return;
        }
    }

    // 2) UI 채우기 (이름/키/몸무게는 읽기전용)
    ui->lineEdit->setText(name);
    ui->lineEdit_2->setText(QString::number(height));
    ui->lineEdit_3->setText(QString::number(weight));
    ui->lineEdit->setReadOnly(true);
    ui->lineEdit_2->setReadOnly(true);
    ui->lineEdit_3->setReadOnly(true);

    if (target > 0.0) ui->lineEdit_4->setText(QString::number(target));
    else              ui->lineEdit_4->clear();

    // 3) 차트 뷰(처음 한 번만 생성) → 다이어트 그래프 레이아웃에 삽입
    if (!m_weightChartView) {
        m_weightChartView = new QChartView(new QChart(), this);
        m_weightChartView->setRenderHint(QPainter::Antialiasing);
        ui->horizontalLayout_11->addWidget(m_weightChartView); // QWidget* 업캐스팅 OK
    }


    // 4) 기본 목표가 없으면 현재 체중 기준 -5kg로 임시 계획
    const double tgt = (target > 0.0) ? target : (weight - 5.0);
    renderGoalChart(weight, tgt);

    // 5) 목표체중 저장 버튼 연결(중복연결 방지)
    if (!m_myInfoConnected) {
        connect(ui->m_button, &QPushButton::clicked, this, [this]{
            bool ok = false;
            const double tgtW = ui->lineEdit_4->text().trimmed().toDouble(&ok);
            if (!ok || tgtW <= 0.0) {
                QMessageBox::warning(this, "입력", "목표 몸무게를 올바르게 입력하세요.");
                return;
            }
            if (!db.isOpen() && !openDb()) return;

            QSqlQuery u(db);
            u.prepare("UPDATE users SET target_weight=? WHERE email=?");
            u.addBindValue(tgtW);
            u.addBindValue(m_currentUserEmail);
            if (!u.exec()) {
                QMessageBox::warning(this, "저장 실패", u.lastError().text());
                return;
            }
            // 그래프 즉시 갱신
            double curW = ui->lineEdit_3->text().toDouble();
            renderGoalChart(curW, tgtW);
            QMessageBox::information(this, "저장", "목표 몸무게를 저장했습니다.");
        });
        m_myInfoConnected = true;
    }
}


void widget::renderGoalChart(double curW, double tgtW)
{
    if (!m_weightChartView) return;

    // --- 실측(라인) + 실측점(스캐터) 준비 ---
    auto *line    = new QLineSeries();      line->setName("Line");
    auto *scatter = new QScatterSeries();   scatter->setName("Scatter");
    scatter->setMarkerShape(QScatterSeries::MarkerShapeCircle);
    scatter->setMarkerSize(9.0);

    // --- 오늘 기준/범위 ---
    QDate today   = QDate::currentDate();
    bool  hasLog  = false;
    QDate minDate = today, maxDate = today;
    double minY   = std::min(curW, tgtW);
    double maxY   = std::max(curW, tgtW);

    // DB에서 실측 기록 로드 → 라인 + 스캐터에 동시에 추가
    {
        QSqlQuery q(db);
        q.prepare("SELECT logged_at, weight FROM weight_log "
                  "WHERE user_email=? ORDER BY logged_at");
        q.addBindValue(m_currentUserEmail);
        if (q.exec()) {
            while (q.next()) {
                const QDate   d = q.value(0).toDate();
                const double  w = q.value(1).toDouble();
                const qint64  t = QDateTime(d.startOfDay()).toMSecsSinceEpoch();

                hasLog = true;
                line->append(t, w);
                scatter->append(t, w);

                if (d < minDate) minDate = d;
                if (d > maxDate) maxDate = d;
                minY = std::min(minY, w);
                maxY = std::max(maxY, w);
            }
        }
    }
    // 기록이 없으면 오늘 값 하나라도 찍어주기
    if (!hasLog) {
        const qint64 t = QDateTime(today.startOfDay()).toMSecsSinceEpoch();
        line->append(t, curW);
        scatter->append(t, curW);
    }

    // --- 목표(스플라인, 8주간 선형 감량/증량) ---
    const int weeks = 8;
    auto *spline = new QSplineSeries();   // 부드러운 선
    spline->setName("Spline");

    for (int i = 0; i <= weeks; ++i) {
        QDate   d = today.addDays(7 * i);
        double  w = curW + (tgtW - curW) * (double(i) / weeks);
        spline->append(QDateTime(d.startOfDay()).toMSecsSinceEpoch(), w);
        if (d > maxDate) maxDate = d;
        minY = std::min(minY, w);
        maxY = std::max(maxY, w);
    }

    // --- 스타일(색/두께) - 스샷 느낌 맞춤 ---
    {
        QPen pLine;   pLine.setWidthF(2.0);   pLine.setColor(QColor("#2F80ED"));  // 파란 라인
        QPen pSpline; pSpline.setWidthF(2.0); pSpline.setColor(QColor("#27AE60")); // 초록 스플라인
        QPen pGrid;   pGrid.setColor(QColor(0,0,0,35));

        line->setPen(pLine);
        spline->setPen(pSpline);
        // 스캐터는 주황 점
        scatter->setColor(QColor("#F2994A"));
        scatter->setBorderColor(QColor("#F2994A"));
        scatter->setPen(QPen(QColor("#F2994A")));
    }

    // --- 차트/축 구성 ---
    QChart *chart = m_weightChartView->chart();
    chart->removeAllSeries();
    for (auto *ax : chart->axes()) chart->removeAxis(ax);

    chart->addSeries(line);
    chart->addSeries(spline);
    chart->addSeries(scatter);

    // X축(날짜)
    auto *x = new QDateTimeAxis();
    x->setFormat("MM/dd");
    x->setTitleText("날짜");
    x->setMin(QDateTime(minDate.startOfDay()));
    x->setMax(QDateTime(maxDate.addDays(7).startOfDay()));
    chart->addAxis(x, Qt::AlignBottom);
    line->attachAxis(x);
    spline->attachAxis(x);
    scatter->attachAxis(x);

    // Y축(체중)
    auto *y = new QValueAxis();
    y->setTitleText("체중(kg)");
    y->setLabelFormat("%.1f");
    y->setRange(minY - 1.0, maxY + 1.0);
    y->setTickCount(6);
    chart->addAxis(y, Qt::AlignLeft);
    line->attachAxis(y);
    spline->attachAxis(y);
    scatter->attachAxis(y);

    // 타이틀/범례/애니메이션
    chart->setTitle("Line and scatter chart");
    chart->legend()->setVisible(true);
    chart->legend()->setAlignment(Qt::AlignTop);
    chart->setAnimationOptions(QChart::SeriesAnimations);

    // 배경을 스샷처럼 깔끔하게
    chart->setBackgroundBrush(Qt::NoBrush);
    m_weightChartView->setRenderHint(QPainter::Antialiasing, true);
}


void upsertTodayWeight(QSqlDatabase& db, const QString& email, double weight) {
    QSqlQuery q(db);
    q.prepare("SELECT id FROM weight_log WHERE user_email=? AND logged_at=CURDATE() LIMIT 1");
    q.addBindValue(email);
    if (q.exec() && q.next()) {
        QSqlQuery u(db);
        u.prepare("UPDATE weight_log SET weight=? WHERE id=?");
        u.addBindValue(weight);
        u.addBindValue(q.value(0));
        u.exec();
    } else {
        QSqlQuery i(db);
        i.prepare("INSERT INTO weight_log(user_email, logged_at, weight) VALUES(?, CURDATE(), ?)");
        i.addBindValue(email);
        i.addBindValue(weight);
        i.exec();
    }
}

// Workout Stats 영역 준비: scrollArea_2 안에 카드 + 차트뷰 넣기
void widget::setupWorkoutStatsUi()
{
    ui->scrollArea_2->setWidgetResizable(true);

    m_statsContent = ui->scrollArea_2->widget();
    if (!m_statsContent) {
        m_statsContent = new QWidget(ui->scrollArea_2);
        ui->scrollArea_2->setWidget(m_statsContent);
    }

    m_statsLayout = qobject_cast<QVBoxLayout*>(m_statsContent->layout());
    if (!m_statsLayout) {
        m_statsLayout = new QVBoxLayout(m_statsContent);
        m_statsLayout->setContentsMargins(10,10,10,10);
        m_statsLayout->setSpacing(12);
    }

    // ── 요약(최근 30일 총 운동 시간) ─────────────────────
    auto summaryCard = new QFrame(m_statsContent);
    summaryCard->setStyleSheet("QFrame{background:#1f1f1f;border:1px solid #444;border-radius:10px;}");
    {
        auto v = new QVBoxLayout(summaryCard);
        v->setContentsMargins(12,10,12,10);
        v->setSpacing(6);
        auto title = new QLabel("최근 30일 요약", summaryCard);
        title->setStyleSheet("font-weight:700;");
        m_statsSummaryLbl = new QLabel("-", summaryCard);
        m_statsSummaryLbl->setStyleSheet("font-size:14px;color:#ccc;");
        v->addWidget(title);
        v->addWidget(m_statsSummaryLbl);
    }
    m_statsLayout->addWidget(summaryCard);

    // ── 라인 + 스플라인 + 스캐터 차트 카드 ───────────────
    auto timeCard = new QFrame(m_statsContent);
    timeCard->setStyleSheet("QFrame{background:#1f1f1f;border:1px solid #444;border-radius:10px;}");
    {
        auto v = new QVBoxLayout(timeCard);
        v->setContentsMargins(10,10,10,10);
        v->setSpacing(6);
        auto title = new QLabel("최근 30일 운동 시간 추이(분)", timeCard);
        title->setStyleSheet("font-weight:700;");
        m_timeChartView = new QChartView(new QChart(), timeCard);
        m_timeChartView->setRenderHint(QPainter::Antialiasing);
        m_timeChartView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        m_timeChartView->setFixedHeight(260);    // 사진 느낌으로 딱 떨어지게
        v->addWidget(title);
        v->addWidget(m_timeChartView, 1);
    }
    m_statsLayout->addWidget(timeCard);

    m_statsLayout->addStretch(1);
}

// DB에서 최근 30일 데이터를 가져와 갱신
void widget::refreshWorkoutStats()
{
    // 로그인 체크
    if (m_currentUserEmail.isEmpty()) {
        if (m_statsSummaryLbl) m_statsSummaryLbl->setText("로그인 후 이용해주세요.");
        if (m_timeChartView && m_timeChartView->chart()) {
            m_timeChartView->chart()->removeAllSeries();
            for (auto *ax : m_timeChartView->chart()->axes()) m_timeChartView->chart()->removeAxis(ax);
        }
        return;
    }
    if (!db.isOpen() && !openDb()) return;

    // 최근 30일 일자별 총 운동초 합계
    QMap<QDate,int> byDay;  // 날짜 → 초
    {
        QSqlQuery q(db);
        q.prepare(
            "SELECT DATE(started_at) AS d, SUM(actual_seconds) AS s "
            "FROM exercise_time_log "
            "WHERE user_email=? AND started_at >= DATE_SUB(CURDATE(), INTERVAL 30 DAY) "
            "GROUP BY DATE(started_at) ORDER BY d"
            );
        q.addBindValue(m_currentUserEmail);
        if (q.exec()) {
            while (q.next()) {
                byDay[q.value(0).toDate()] = q.value(1).toInt();
            }
        }
    }

    // 연속 31일(오늘 포함)로 0값 채우기
    QVector<QPair<QDate,int>> daily;
    QDate today = QDate::currentDate();
    QDate from  = today.addDays(-30);
    int totalSecs = 0, nonzeroDays = 0;
    for (QDate d = from; d <= today; d = d.addDays(1)) {
        int s = byDay.value(d, 0);
        daily.push_back({d, s});
        totalSecs += s;
        if (s > 0) ++nonzeroDays;
    }

    // 요약 라벨
    const int totalMin = totalSecs / 60;
    const int h = totalMin / 60;
    const int m = totalMin % 60;
    const double avgPerDay = daily.isEmpty() ? 0.0 : (totalMin / double(daily.size()));
    if (m_statsSummaryLbl) {
        m_statsSummaryLbl->setText(
            QString("총 %1시간 %2분 / 하루 평균 %3분  (기록일수 %4일)")
                .arg(h).arg(m).arg(qRound(avgPerDay)).arg(nonzeroDays));
    }

    // 차트 그리기
    renderWorkoutTimeChart(daily);
}

// “그 사진 느낌” → Line(파랑), Spline(초록=이동평균), Scatter(주황 점)
void widget::renderWorkoutTimeChart(const QVector<QPair<QDate,int>>& dailySecs)
{
    if (!m_timeChartView) return;

    auto *line    = new QLineSeries();    line->setName("Line");
    auto *spline  = new QSplineSeries();  spline->setName("Spline");
    auto *scatter = new QScatterSeries(); scatter->setName("Scatter");
    scatter->setMarkerShape(QScatterSeries::MarkerShapeCircle);
    scatter->setMarkerSize(9.0);

    // 값/범위 계산
    double minY = 0.0, maxY = 10.0;
    QDate minD = dailySecs.isEmpty() ? QDate::currentDate() : dailySecs.first().first;
    QDate maxD = dailySecs.isEmpty() ? QDate::currentDate() : dailySecs.last().first;

    // 7일 이동평균(분)
    QVector<double> mins;
    mins.reserve(dailySecs.size());
    for (auto &p : dailySecs) mins.push_back(p.second / 60.0);

    QVector<double> ma;  ma.resize(mins.size());
    for (int i=0;i<mins.size();++i) {
        int s = qMax(0, i-6), e = i;
        double sum = 0.0; int cnt = 0;
        for (int k=s;k<=e;++k) { sum += mins[k]; ++cnt; }
        ma[i] = (cnt>0) ? sum/cnt : 0.0;
    }

    for (int i=0;i<dailySecs.size();++i) {
        const QDate d = dailySecs[i].first;
        const qint64 t = QDateTime(d.startOfDay()).toMSecsSinceEpoch();

        const double vMin = mins[i];
        line->append(t, vMin);
        scatter->append(t, vMin);
        spline->append(t, ma[i]);

        minD = qMin(minD, d);
        maxD = qMax(maxD, d);
        if (vMin > maxY) maxY = vMin;
    }
    maxY = qMax(maxY, 10.0);   // 최소 스케일 확보

    // 색/두께(샘플 스크린샷 톤)
    QPen pLine;   pLine.setWidthF(2.0);   pLine.setColor(QColor("#2F80ED"));
    QPen pSpline; pSpline.setWidthF(2.0); pSpline.setColor(QColor("#27AE60"));
    line->setPen(pLine);
    spline->setPen(pSpline);
    scatter->setColor(QColor("#F2994A"));
    scatter->setBorderColor(QColor("#F2994A"));

    // 차트 리셋
    QChart *chart = m_timeChartView->chart();
    chart->removeAllSeries();
    for (auto *ax : chart->axes()) chart->removeAxis(ax);

    chart->addSeries(line);
    chart->addSeries(spline);
    chart->addSeries(scatter);

    // X축(날짜)
    auto *x = new QDateTimeAxis();
    x->setFormat("MM/dd");
    x->setTitleText("날짜");
    x->setMin(QDateTime(minD.startOfDay()));
    x->setMax(QDateTime(maxD.addDays(1).startOfDay()));
    chart->addAxis(x, Qt::AlignBottom);
    line->attachAxis(x);
    spline->attachAxis(x);
    scatter->attachAxis(x);

    // Y축(분)
    auto *y = new QValueAxis();
    y->setTitleText("운동 시간(분)");
    y->setLabelFormat("%.0f");
    y->setRange(0, std::ceil(maxY/10.0)*10.0 + 10.0);
    y->setTickCount(6);
    chart->addAxis(y, Qt::AlignLeft);
    line->attachAxis(y);
    spline->attachAxis(y);
    scatter->attachAxis(y);

    chart->setTitle("Line and scatter chart");
    chart->legend()->setVisible(true);
    chart->legend()->setAlignment(Qt::AlignTop);
    chart->setAnimationOptions(QChart::SeriesAnimations);
    chart->setBackgroundBrush(Qt::NoBrush);
    m_timeChartView->setRenderHint(QPainter::Antialiasing, true);
}

void widget::setupPtChatUi()
{
    ui->scrollArea_3->setWidgetResizable(true);

    m_ptContent = ui->scrollArea_3->widget();
    if(!m_ptContent){ m_ptContent = new QWidget(ui->scrollArea_3); ui->scrollArea_3->setWidget(m_ptContent); }

    m_ptLayout = qobject_cast<QHBoxLayout*>(m_ptContent->layout());
    if(!m_ptLayout){
        m_ptLayout = new QHBoxLayout(m_ptContent);
        m_ptLayout->setContentsMargins(10,10,10,10);
        m_ptLayout->setSpacing(12);
    }

    // 좌측: 검색 + PT 목록 + 페어 버튼
    auto left = new QFrame(m_ptContent);
    left->setStyleSheet("QFrame{background:#1f1f1f;border:1px solid #444;border-radius:10px;}");
    auto lv = new QVBoxLayout(left); lv->setContentsMargins(10,10,10,10); lv->setSpacing(6);

    auto srow = new QHBoxLayout;
    m_ptSearch  = new QLineEdit(left);
    m_ptSearch->setPlaceholderText("PT 검색");
    m_ptRefresh = new QToolButton(left);  m_ptRefresh->setText("새로고침");
    srow->addWidget(m_ptSearch,1); srow->addWidget(m_ptRefresh);
    lv->addLayout(srow);

    m_ptList = new QListWidget(left);
    lv->addWidget(m_ptList,1);

    m_pairBtn = new QToolButton(left); m_pairBtn->setText("선택한 PT와 연결");
    lv->addWidget(m_pairBtn);

    // 우측: 상태 + 채팅창 + 입력줄
    auto right = new QFrame(m_ptContent);
    right->setStyleSheet("QFrame{background:#1f1f1f;border:1px solid #444;border-radius:10px;}");
    auto rv = new QVBoxLayout(right); rv->setContentsMargins(10,10,10,10); rv->setSpacing(6);

    m_pairLbl  = new QLabel("연결되지 않음", right);
    m_pairLbl->setStyleSheet("font-weight:700;color:#ccc;");
    rv->addWidget(m_pairLbl);

    m_chatView = new QTextBrowser(right);
    m_chatView->setOpenExternalLinks(true);
    rv->addWidget(m_chatView,1);

    auto irow = new QHBoxLayout;
    m_chatEdit = new QLineEdit(right); m_chatEdit->setPlaceholderText("메시지를 입력하세요");
    m_sendBtn  = new QToolButton(right); m_sendBtn->setText("보내기");
    irow->addWidget(m_chatEdit,1); irow->addWidget(m_sendBtn);
    rv->addLayout(irow);

    m_ptLayout->addWidget(left,  3);
    m_ptLayout->addWidget(right, 7);

    // 이벤트
    connect(m_ptRefresh, &QToolButton::clicked, this, &widget::ptRequestPtList);
    connect(m_ptSearch,  &QLineEdit::textChanged, this, [this](const QString& t){
        for(int i=0;i<m_ptList->count();++i){
            auto *it = m_ptList->item(i);
            it->setHidden(!it->text().contains(t, Qt::CaseInsensitive));
        }
    });
    connect(m_ptList, &QListWidget::itemDoubleClicked, this, [this]{ ptChooseSelectedPT(); });
    connect(m_pairBtn,&QToolButton::clicked, this, &widget::ptChooseSelectedPT);
    connect(m_sendBtn, &QToolButton::clicked, this, [this]{
        const QString msg = m_chatEdit->text().trimmed(); if(msg.isEmpty()) return;
        ptSendJson({{"type","chat"},{"text",msg}});
        ptAppendChat("me", msg, QDateTime::currentDateTime(), true);
        saveChatToDb(m_partnerId, "me", msg, QDateTime::currentDateTime());
        m_chatEdit->clear();
    });
    connect(m_chatEdit,&QLineEdit::returnPressed, m_sendBtn, &QToolButton::click);

    // 소켓
    m_chatSock = new QTcpSocket(this);
    connect(m_chatSock, &QTcpSocket::readyRead,    this, &widget::ptOnReadyRead);
    connect(m_chatSock, &QTcpSocket::connected,    this, [this]{ ptLogin(); });
    connect(m_chatSock, &QTcpSocket::disconnected, this, [this]{
        m_ptLogged=false; m_ptPaired=false; m_partnerId.clear();
        m_pairLbl->setText("서버 연결 끊김");
    });
}


void widget::ptEnterRoom()
{
    if(m_currentUserEmail.isEmpty()){
        QMessageBox::information(this,"알림","로그인 후 이용해주세요.");
        return;
    }
    ptConnect();
    // 접속 후 connected 신호에서 ptLogin() 호출됨
    if(m_chatSock->state()==QTcpSocket::ConnectedState){
        if(!m_ptLogged) ptLogin();
        ptRequestPtList();
    }
}

void widget::ptConnect()
{
    if (m_chatSock->state()==QTcpSocket::ConnectingState ||
        m_chatSock->state()==QTcpSocket::ConnectedState) return;

    m_pairLbl->setText("서버 연결중…");
    m_chatSock->connectToHost(QString::fromUtf8(kPT_HOST), kPT_PORT); // ← 문자열 오버로드
}

void widget::ptLogin()
{
    // 이메일을 id로 사용(공백/공백문자 제거)
    QString id = m_currentUserEmail; id.replace(' ', '_');
    ptSendJson({{"type","login"},{"id",id},{"role","user"}});
}

void widget::ptRequestPtList()
{
    if(!m_ptLogged && m_chatSock->state()==QTcpSocket::ConnectedState) ptLogin();
    ptSendJson({{"type","list_pts"}});
}

void widget::ptChooseSelectedPT()
{
    auto *it = m_ptList->currentItem();
    if(!it){ QMessageBox::information(this,"선택","PT를 선택하세요."); return; }
    const QString pid = it->data(Qt::UserRole).toString().isEmpty() ? it->text() : it->data(Qt::UserRole).toString();
    ptSendJson({{"type","set_partner"},{"partner_id",pid}});
}

void widget::ptSendJson(const QJsonObject& o)
{
    if(m_chatSock->state()!=QTcpSocket::ConnectedState) return;
    QByteArray b = QJsonDocument(o).toJson(QJsonDocument::Compact);
    b.append('\n');
    m_chatSock->write(b);
}

void widget::ptOnReadyRead()
{
    m_chatBuf += m_chatSock->readAll();
    while(true){
        int pos = m_chatBuf.indexOf('\n'); if(pos<0) break;
        QByteArray one = m_chatBuf.left(pos); m_chatBuf.remove(0,pos+1);
        QJsonParseError pe{};
        auto doc = QJsonDocument::fromJson(one,&pe);
        if(pe.error!=QJsonParseError::NoError || !doc.isObject()) continue;
        ptHandle(doc.object());
    }
}

void widget::ptHandle(const QJsonObject& m)
{
    const QString type = m.value("type").toString();

    if(type=="hello"){
        // ignore
        return;
    }
    if(type=="login"){
        const bool ok = m.value("ok").toBool();
        m_ptLogged = ok;
        m_pairLbl->setText(ok ? "로그인 완료" : "로그인 실패");
        if(ok) ptRequestPtList();
        return;
    }
    if(type=="list_pts"){
        m_ptList->clear();
        const auto arr = m.value("items").toArray();
        for(const auto& v : arr){
            const QString id = v.toString();
            auto *it = new QListWidgetItem(id);
            it->setData(Qt::UserRole, id);
            m_ptList->addItem(it);
        }
        if(m_ptList->count()==0){
            m_ptList->addItem(new QListWidgetItem("온라인 PT가 없습니다"));
        }
        return;
    }
    if(type=="set_partner"){
        const bool ok = m.value("ok").toBool();
        if(ok){
            m_partnerId = m.value("with").toString();
            m_ptPaired = true;
            m_pairLbl->setText(QString("연결됨: %1").arg(m_partnerId));
            m_chatView->clear();
            loadChatHistory(m_partnerId);
        }else{
            QMessageBox::warning(this,"연결 실패", m.value("msg").toString());
        }
        return;
    }
    if(type=="paired"){
        // PT 측에서 역으로 페어링 통지
        m_partnerId = m.value("with").toString();
        m_ptPaired = true;
        m_pairLbl->setText(QString("연결됨: %1").arg(m_partnerId));
        m_chatView->clear();
        loadChatHistory(m_partnerId);
        return;
    }
    if(type=="unpaired"){
        m_ptPaired=false;
        m_pairLbl->setText("연결 해제됨");
        return;
    }
    if(type=="partner_left"){
        m_ptPaired=false;
        m_pairLbl->setText("상대가 나갔습니다");
        return;
    }
    if(type=="chat"){
        const QString from = m.value("from").toString();
        const QString text = m.value("text").toString();
        const QDateTime ts = QDateTime::currentDateTime();
        ptAppendChat(from, text, ts, /*mine=*/false);
        saveChatToDb(m_partnerId.isEmpty()?from:m_partnerId, "partner", text, ts);
        return;
    }
    if(type=="error"){
        qWarning() << "chat error:" << m;
        return;
    }
}

void widget::ptAppendChat(const QString& from, const QString& text, const QDateTime& ts, bool mine)
{
    const QString who = mine ? "나" : from;
    const QString when = ts.toString("MM/dd hh:mm");
    const QString line = QString("<span style='color:%1'>[%2] <b>%3</b></span> %4")
                             .arg(mine ? "#2F80ED" : "#27AE60")
                             .arg(when)
                             .arg(who.toHtmlEscaped())
                             .arg(text.toHtmlEscaped());
    m_chatView->append(line);
}

void widget::saveChatToDb(const QString& partner, const QString& sender, const QString& text, const QDateTime& ts)
{
    if(m_currentUserEmail.isEmpty()) return;
    if(!db.isOpen() && !openDb()) return;
    QSqlQuery q(db);
    q.prepare("INSERT INTO chat_log(user_email, partner_id, sender, text, sent_at) VALUES(?,?,?,?,?)");
    q.addBindValue(m_currentUserEmail);
    q.addBindValue(partner);
    q.addBindValue(sender);    // "me" | "partner"
    q.addBindValue(text);
    q.addBindValue(ts);
    if(!q.exec()) qWarning() << "chat_log insert:" << q.lastError().text();
}

void widget::loadChatHistory(const QString& partner)
{
    if(m_currentUserEmail.isEmpty()) return;
    if(!db.isOpen() && !openDb()) return;

    QSqlQuery q(db);
    q.prepare("SELECT sender, text, sent_at FROM chat_log "
              "WHERE user_email=? AND partner_id=? "
              "ORDER BY sent_at ASC LIMIT 500");
    q.addBindValue(m_currentUserEmail);
    q.addBindValue(partner);
    if(!q.exec()) return;

    while(q.next()){
        const bool mine = (q.value(0).toString()=="me");
        ptAppendChat(mine? "me" : partner,
                     q.value(1).toString(),
                     q.value(2).toDateTime(),
                     mine);
    }
}
