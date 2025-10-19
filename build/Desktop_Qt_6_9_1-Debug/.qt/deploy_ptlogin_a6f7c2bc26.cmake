include("/home/aiot116/untitled2/build/Desktop_Qt_6_9_1-Debug/.qt/QtDeploySupport.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/ptlogin-plugins.cmake" OPTIONAL)
set(__QT_DEPLOY_I18N_CATALOGS "qtbase")

qt6_deploy_runtime_dependencies(
    EXECUTABLE /home/aiot116/untitled2/build/Desktop_Qt_6_9_1-Debug/ptlogin
    GENERATE_QT_CONF
)
