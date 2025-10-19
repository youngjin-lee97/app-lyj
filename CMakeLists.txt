cmake_minimum_required(VERSION 3.19)
project(untitled2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Qt 자동 처리
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Qt 모듈
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Sql Network Charts)

# ===== ① 클라이언트 앱 =====
qt_add_executable(untitled2
    WIN32 MACOSX_BUNDLE
    main.cpp
    widget.cpp
    widget.h
    widget.ui
    resources.qrc
    home_training_widgets.h
)
target_link_libraries(untitled2
    PRIVATE Qt6::Core Qt6::Widgets Qt6::Sql Qt6::Network Qt6::Charts
)

# (선택) 배포 스크립트 — 클라이언트만
include(GNUInstallDirs)
install(TARGETS untitled2
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
qt_generate_deploy_app_script(
    TARGET untitled2
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})

# ===== ② PT 전용 로그인/채팅 앱 (별도 실행 파일) =====
qt_add_executable(ptlogin
    WIN32 MACOSX_BUNDLE
    ptlogin/main.cpp
    ptlogin/ptwindow.cpp
    ptlogin/ptwindow.h
)
target_link_libraries(ptlogin PRIVATE Qt6::Widgets Qt6::Network)

# (선택) 배포 스크립트 — ptlogin
qt_generate_deploy_app_script(
    TARGET ptlogin
    OUTPUT_SCRIPT deploy_ptlogin
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(TARGETS ptlogin
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
install(SCRIPT ${deploy_ptlogin})

# ===== ③ 채팅 서버 (콘솔) — UI/ptlogin 코드 절대 포함 X =====
qt_add_executable(pt_chat_server
    server/pt_chat_server.cpp       # 오직 이 파일만!
)
target_link_libraries(pt_chat_server PRIVATE Qt6::Core Qt6::Network)

# ===== ④ 서버(UI) — 선택 =====
qt_add_executable(pt_chat_server_ui
    WIN32
    pt_chat_server_ui.cpp
)
target_link_libraries(pt_chat_server_ui PRIVATE Qt6::Core Qt6::Widgets Qt6::Network)
