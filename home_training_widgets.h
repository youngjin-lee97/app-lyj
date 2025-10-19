#pragma once

#include <QFrame>
#include <QLabel>
#include <QToolButton>
#include <QLineEdit>
#include <QCheckBox>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QScrollArea>
#include <QPushButton>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QDateTime>
#include <QPixmap>
#include <QVector>
#include <QDebug>

// ──────────────────────────────────────────────────────────────
// 단일 홈트 아이템: (좌)사진 (중)운동명 (우)입력(중량kg/세트/세트당) + 선택체크
// ──────────────────────────────────────────────────────────────
class HomeTrainingItemWidget : public QFrame
{
public:
    explicit HomeTrainingItemWidget(const QString& name,
                                    const QString& imgPath,
                                    double weightKg,
                                    int sets,            // 세트
                                    int repsPerSet,      // 세트당 개수
                                    QWidget* parent=nullptr)
        : QFrame(parent), m_imagePath(imgPath)
    {
        setFrameShape(QFrame::StyledPanel);
        setLineWidth(1);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setMinimumHeight(140);
        setAttribute(Qt::WA_StyledBackground, true);
        setStyleSheet("background-color:#2b2b2b; border:1px solid #444; border-radius:8px;");

        // (좌) 이미지
        imageLabel = new QLabel(this);
        imageLabel->setFixedSize(70, 80);
        imageLabel->setAlignment(Qt::AlignCenter);
        imageLabel->setStyleSheet("background:#222;");
        if (!m_imagePath.isEmpty()) {
            QPixmap px(m_imagePath);
            if (!px.isNull()) {
                imageLabel->setPixmap(px.scaled(imageLabel->size(),
                                                Qt::KeepAspectRatio,
                                                Qt::SmoothTransformation));
            }
        }

        // (중) 운동명
        nameLabel = new QLabel(name, this);
        nameLabel->setStyleSheet("font-weight:600; font-size:16px;");

        // (우상단) 선택 체크
        selectCheck = new QCheckBox("선택", this);
        selectCheck->setChecked(false);
        connect(selectCheck, &QCheckBox::toggled, this, [this](bool on){
            this->setStyleSheet(on
                                    ? "background-color:#334; border:1px solid #556; border-radius:8px;"
                                    : "background-color:#2b2b2b; border:1px solid #444; border-radius:8px;");
        });

        // (우) 입력들: ★중량(kg) / 세트 / 세트당
        weightSpin = new QDoubleSpinBox(this);
        weightSpin->setRange(0.0, 999.0);
        weightSpin->setDecimals(1);
        weightSpin->setSingleStep(2.5);
        weightSpin->setSuffix(" kg");
        weightSpin->setValue(weightKg);

        setsSpin = new QSpinBox(this);
        setsSpin->setRange(1, 20);
        setsSpin->setValue(qMax(1, sets));
        setsSpin->setSuffix(" 세트");

        repsSpin = new QSpinBox(this);
        repsSpin->setRange(1, 200);
        repsSpin->setValue(qMax(1, repsPerSet));
        repsSpin->setSuffix(" 개");

        // 상단 그리드
        auto grid = new QGridLayout;
        grid->setContentsMargins(8, 8, 4, 4);
        grid->setHorizontalSpacing(10);
        grid->setVerticalSpacing(4);

        grid->addWidget(imageLabel, 0, 0, 2, 1);

        auto titleRow = new QHBoxLayout;
        titleRow->setContentsMargins(0,0,0,0);
        titleRow->addWidget(nameLabel);
        titleRow->addStretch();
        titleRow->addWidget(selectCheck);
        grid->addLayout(titleRow, 0, 1, 1, 3);

        grid->addWidget(new QLabel("중량", this),   1, 1);
        grid->addWidget(new QLabel("세트", this),   1, 2);
        grid->addWidget(new QLabel("세트당", this), 1, 3);

        grid->addWidget(weightSpin, 2, 1);
        grid->addWidget(setsSpin,   2, 2);
        grid->addWidget(repsSpin,   2, 3);

        auto v = new QVBoxLayout(this);
        v->setContentsMargins(8, 8, 8, 8);
        v->setSpacing(6);
        v->addLayout(grid);

        auto spacer = new QWidget(this);
        spacer->setFixedHeight(4);
        v->addWidget(spacer);
    }

    // 접근자
    bool    isSelected()   const { return selectCheck && selectCheck->isChecked(); }
    QString exerciseName() const { return nameLabel ? nameLabel->text() : QString(); }
    double  weightKg()     const { return weightSpin->value(); }
    int     sets()         const { return setsSpin->value(); }
    int     reps()         const { return repsSpin->value(); }
    QString imagePath()    const { return m_imagePath; }

private:
    QLabel*          imageLabel   = nullptr;
    QLabel*          nameLabel    = nullptr;
    QCheckBox*       selectCheck  = nullptr;
    QDoubleSpinBox*  weightSpin   = nullptr;
    QSpinBox*        setsSpin     = nullptr;
    QSpinBox*        repsSpin     = nullptr;
    QString          m_imagePath;
};


// ──────────────────────────────────────────────────────────────
// 홈트 패널: 검색바 + 리스트 + [선택 저장] 버튼
//  - addExerciseItem(...) 로 아이템 추가
//  - setDatabase(db) 로 DB 핸들 주입(이미 open 상태여야 함)
//  - “선택 저장” 클릭 시 선택된 아이템만 INSERT
// ──────────────────────────────────────────────────────────────
class HomeTrainingPanel : public QFrame
{
public:
    explicit HomeTrainingPanel(QWidget* parent=nullptr)
        : QFrame(parent)
    {
        setAttribute(Qt::WA_StyledBackground, true);
        setStyleSheet("background:#1f1f1f; border:1px solid #333; border-radius:8px;");

        auto root = new QVBoxLayout(this);
        root->setContentsMargins(8,8,8,8);
        root->setSpacing(8);

        // ── 상단: 검색바 + 초기화 + 선택 저장 ─────────────────
        auto bar = new QWidget(this);
        auto bh  = new QHBoxLayout(bar);
        bh->setContentsMargins(0,0,0,0);
        bh->setSpacing(6);

        auto lbl = new QLabel("검색", bar);
        searchEdit = new QLineEdit(bar);
        searchEdit->setPlaceholderText("운동명 검색 (푸쉬업, 스쿼트, 플랭크...)");

        clearBtn = new QToolButton(bar);
        clearBtn->setText("초기화");

        saveBtn = new QPushButton("선택 저장", bar);

        bh->addWidget(lbl);
        bh->addWidget(searchEdit, 1);
        bh->addWidget(clearBtn);
        bh->addSpacing(8);
        bh->addWidget(saveBtn);

        root->addWidget(bar);

        // ── 중앙: 스크롤 리스트 ───────────────────────────────
        scroll = new QScrollArea(this);
        scroll->setWidgetResizable(true);

        listHost = new QWidget(scroll);
        listLay  = new QVBoxLayout(listHost);
        listLay->setContentsMargins(0,0,0,0);
        listLay->setSpacing(10);
        listLay->setAlignment(Qt::AlignTop);

        scroll->setWidget(listHost);
        root->addWidget(scroll, 1);

        // 연결
        connect(searchEdit, &QLineEdit::textChanged, this, [this](const QString& t){
            filterItems(t);
        });
        connect(clearBtn, &QToolButton::clicked, this, [this]{
            searchEdit->clear();
        });
        connect(saveBtn, &QPushButton::clicked, this, [this]{
            saveSelectedToDb();
        });
    }

    // DB 주입 (이미 open된 연결을 넘겨주세요)
    void setDatabase(const QSqlDatabase& db) { database = db; }

    // 아이템 추가
    void addExerciseItem(const QString& name,
                         const QString& imagePath,
                         double weightKg,
                         int sets,
                         int repsPerSet)
    {
        auto* item = new HomeTrainingItemWidget(name, imagePath, weightKg, sets, repsPerSet, listHost);
        listLay->addWidget(item);
    }

    // 테이블명 변경 가능(기본: home_exercise)
    void setTableName(const QString& t) { tableName = t; }

private:
    // 위젯들
    QLineEdit*    searchEdit = nullptr;
    QToolButton*  clearBtn   = nullptr;
    QPushButton*  saveBtn    = nullptr;
    QScrollArea*  scroll     = nullptr;
    QWidget*      listHost   = nullptr;
    QVBoxLayout*  listLay    = nullptr;

    // DB 핸들 & 테이블명
    QSqlDatabase  database;
    QString       tableName = QStringLiteral("home_exercise");

    void filterItems(const QString& text)
    {
        const QString term = text.trimmed();
        const auto kids = listHost->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
        for (auto* w : kids) {
            auto* it = dynamic_cast<HomeTrainingItemWidget*>(w);
            if (!it) continue;
            const bool show = term.isEmpty()
                              || it->exerciseName().contains(term, Qt::CaseInsensitive);
            it->setVisible(show);
        }
    }

    void saveSelectedToDb()
    {
        if (!database.isValid() || !database.isOpen()) {
            qWarning() << "[HomeTrainingPanel] DB가 열려있지 않습니다.";
            return;
        }

        const QDateTime now = QDateTime::currentDateTime();

        QSqlQuery q(database);
        const QString sql =
            QStringLiteral("INSERT INTO %1 "
                           "(exercise_name, weight_kg, sets, reps_per_set, image_path, created_at) "
                           "VALUES (?, ?, ?, ?, ?, ?)")
                .arg(tableName);

        if (!q.prepare(sql)) {
            qWarning() << "[HomeTrainingPanel] prepare 실패:" << q.lastError().text();
            return;
        }

        int inserted = 0;
        const auto kids = listHost->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
        for (auto* w : kids) {
            auto* it = dynamic_cast<HomeTrainingItemWidget*>(w);
            if (!it || !it->isSelected())
                continue;

            q.addBindValue(it->exerciseName());
            q.addBindValue(it->weightKg());
            q.addBindValue(it->sets());
            q.addBindValue(it->reps());
            q.addBindValue(it->imagePath());
            q.addBindValue(now);

            if (!q.exec()) {
                qWarning() << "[HomeTrainingPanel] INSERT 실패:" << q.lastError().text();
            } else {
                inserted++;
            }
        }

        qDebug() << "[HomeTrainingPanel] 저장 완료 - 행 수:" << inserted;
    }
};
