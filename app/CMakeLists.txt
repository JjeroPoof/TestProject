find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)

file(GLOB_RECURSE APP_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h"
)

qt_add_executable(app
    ${APP_SOURCES}
)

target_link_libraries(app
    PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick codec
)

qt_policy(SET QTP0001 NEW)

file(GLOB_RECURSE QML_FILES RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}
    "qml/*.qml"
)

qt_add_qml_module(app
    URI testproject.main.ui
    VERSION 1.0
    QML_FILES ${QML_FILES}
)
