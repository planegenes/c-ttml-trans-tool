cmake_minimum_required(VERSION 3.21)

project(F-TTML-Tool VERSION 1.0.0 LANGUAGES CXX)

# 第四位版本号（TWEAK）用 LyricParser 的组合版本（Major*1000+Minor+Patch），
# 与旧版 ttml-tool 的 4 段式版本（如 1.23.22.1006）保持一致。
# LYRIC_VERSION_COMBINED 要等 add_subdirectory(third_party/LyricParser) 之后才有，
# 所以 version.rc 的 configure_file 放到第 5c 节去做。
string(TIMESTAMP CURRENT_YEAR "%Y")

# ============================================================
# 0. 子模块存在性检查
#    ElaWidgetTools 以 git submodule 方式引用，源码不在本仓库历史里。
# ============================================================
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ElaWidgetTools/ElaWidgetTools/CMakeLists.txt")
    message(FATAL_ERROR
        "缺少 ElaWidgetTools 子模块。请先在项目根目录执行：\n"
        "  git submodule update --init --recursive")
endif()

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LyricParser/CMakeLists.txt")
    message(FATAL_ERROR
        "缺少 LyricParser 子模块。请先在项目根目录执行：\n"
        "  git submodule update --init --recursive")
endif()

# ============================================================
# 1. 基础设置
# ============================================================
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ElaWidgetTools 的库 CMakeLists 自己不设这三个开关（只有它仓库顶层设了，
# 而我们刻意跳过顶层），所以必须由父作用域提供，否则 moc/uic/rcc 全部不生效。
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

if(MSVC)
    # /utf-8：源码含中文字面量；/permissive-：贴近标准；/Zc:__cplusplus：修正 __cplusplus 值
    add_compile_options(/utf-8 /permissive- /Zc:__cplusplus)
endif()

# ============================================================
# 2. Qt
# ============================================================
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets Network)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Network)

if(QT_VERSION_MAJOR LESS 6)
    message(FATAL_ERROR "ElaWidgetTools V3 需要 Qt6，当前为 Qt${QT_VERSION}。")
endif()
message(STATUS "F-TTML-Tool: Qt ${QT_VERSION} @ ${QT6_INSTALL_PREFIX}")

# ============================================================
# 2b. 歌词编解码：在「本地私有实现 / 空槽位」之间二选一
#   核心接口是纯 C 的（src/utils/krc_codec.h，不含任何 Qt 类型），
#   对应的 C++ 便利包装在 krc_codec_cpp.hpp（inline，无额外编译单元）。
#   真实实现在 private/（被 .gitignore 排除，不随仓库分发），
#   仓库里只有 src/utils/*_codec_stub.cpp。
#   必须在 qt_add_executable 之前决定，因为源文件列表要引用这两个变量。
# ============================================================
function(fttml_pick_codec name)
    set(_stub "${CMAKE_CURRENT_SOURCE_DIR}/src/utils/${name}_codec_stub.cpp")
    set(_private "${CMAKE_CURRENT_SOURCE_DIR}/private/${name}_codec.cpp")

    if(EXISTS "${_private}")
        set(${name}_codec_source "${_private}" PARENT_SCOPE)
        message(STATUS "歌词编解码(${name})：使用私有实现 private/${name}_codec.cpp")
    else()
        set(${name}_codec_source "${_stub}" PARENT_SCOPE)
        message(STATUS "歌词编解码(${name})：未找到私有实现，使用空槽位（对应菜单项会提示功能未提供）")
    endif()
endfunction()

fttml_pick_codec(krc)

# ============================================================
# 3. 主程序
#    必须在 add_subdirectory 之前定义：上游库的 project() 会改写
#    PROJECT_NAME / PROJECT_VERSION / PROJECT_SOURCE_DIR。
# ============================================================
qt_add_executable(F-TTML-Tool
    MANUAL_FINALIZATION
    main.cpp
    mainwindow.cpp
    mainwindow.h
    "${CMAKE_CURRENT_BINARY_DIR}/version.rc"
    src/config/app_config.cpp
    src/config/app_config.h
    src/utils/misc.cpp
    src/utils/misc.h
    src/utils/krc_codec.h
    src/utils/krc_codec_cpp.hpp
    ${krc_codec_source}
    src/utils/opencc_converter.cpp
    src/utils/opencc_converter.h
    src/utils/http_client.cpp
    src/utils/http_client.h
    src/utils/qq_music.cpp
    src/utils/qq_music.h
    src/utils/ttml_offset.cpp
    src/utils/ttml_offset.h
    src/ui/input_dialog.cpp
    src/ui/input_dialog.h
    src/ui/copyable_rows_dialog.cpp
    src/ui/copyable_rows_dialog.h
    src/ui/lang_select_dialog.cpp
    src/ui/lang_select_dialog.h
    src/ui/select_dialog.cpp
    src/ui/select_dialog.h
    src/ui/ttml_editor.cpp
    src/ui/ttml_editor.h
    src/ui/time_format_dialog.cpp
    src/ui/time_format_dialog.h
    resources/res.qrc
)

set_target_properties(F-TTML-Tool PROPERTIES
    WIN32_EXECUTABLE TRUE
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
    OUTPUT_NAME "F-TTML-Tool"
)

# ============================================================
# 3b. 项目语言风格头
#    and / or / not 是 C++ 原生替代记号，无需宏；
#    elif 不是标准语法，这里补一个（不依赖 lyric 库间接提供）。
#    只注入主 target，不污染 ElaWidgetTools 上游代码。
#    注意 /FI 只写文件名、靠 include 目录解析：
#    写成 /FI"绝对路径" 会被 CMake 把引号一起转义，报 C1083。
# ============================================================
target_include_directories(F-TTML-Tool PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/common")
# ferrous_opencc 的头文件（opencc.h）不在标准位置，单独加一个 include 目录
target_include_directories(F-TTML-Tool PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ferrous_opencc")
if(MSVC)
    target_compile_options(F-TTML-Tool PRIVATE /FIcpp_style.hpp)
else()
    target_compile_options(F-TTML-Tool PRIVATE -include cpp_style.hpp)
endif()

# ============================================================
# 4. 补齐上游硬依赖的 Qt6::WidgetsPrivate
#    Qt 的 Windows 安装（D:\Qt\6.7.1*）没有导出 Qt6WidgetsPrivate 的 CMake 包，
#    但私有头文件本身是齐的。这里用 INTERFACE IMPORTED 伪造一个，
#    不改上游任何源码。
# ============================================================
if(NOT TARGET Qt6::WidgetsPrivate)
    if(NOT QT6_INSTALL_PREFIX)
        get_filename_component(QT6_INSTALL_PREFIX "${Qt6_DIR}/../../.." ABSOLUTE)
    endif()

    set(_qt_private_dirs
        "${QT6_INSTALL_PREFIX}/include/QtWidgets/${Qt6_VERSION}/QtWidgets/private"
        "${QT6_INSTALL_PREFIX}/include/QtGui/${Qt6_VERSION}/QtGui/private"
        "${QT6_INSTALL_PREFIX}/include/QtCore/${Qt6_VERSION}/QtCore/private"
    )
    add_library(Qt6::WidgetsPrivate INTERFACE IMPORTED GLOBAL)
    set_target_properties(Qt6::WidgetsPrivate PROPERTIES
        INTERFACE_LINK_LIBRARIES "Qt6::Widgets"
        INTERFACE_INCLUDE_DIRECTORIES "${_qt_private_dirs}"
    )
    message(STATUS "已为 Qt6::WidgetsPrivate 注入私有头路径（shim）")
endif()

# ============================================================
# 5. 引入 ElaWidgetTools
#    - 只 add_subdirectory 库本体，跳过上游顶层 CMakeLists.txt：
#      顶层有 `QT_VERSION > 6.7.0` 的 FATAL_ERROR 闸门与硬编码的 QT_SDK_DIR，
#      跳过后两者都不会触发。
#    - 临时把标准降到 C++17，避免用 C++23 去编译上游 400+ 个源文件。
# ============================================================
# 静态 Qt 时必须把 ElaWidgetTools 也编成 STATIC：否则 Qt 会被静态链接进
# ElaWidgetTools.dll，与 exe 各持一份独立的 Qt 实例，运行时元对象、单例、
# 跨模块信号槽全部失效。必须在 add_subdirectory 之前设好（子目录的 option() 读 cache）。
# 静态 Qt 时必须把 ElaWidgetTools 也编成 STATIC：否则 Qt 会被静态链接进
# ElaWidgetTools.dll，与 exe 各持一份独立的 Qt 实例，运行时元对象、单例、
# 跨模块信号槽全部失效。必须在 add_subdirectory 之前设好（子目录的 option() 读 cache）。
#
# 判定方式：看 Qt 安装目录的 bin 下有没有 Qt6Core.dll。
# （不能用 QT_STATIC 宏判断 —— 静态 Qt 的 QT_STATIC 定义在
#   include/QtCore/qtcore-config.h 里，并不通过 CMake 的
#   INTERFACE_COMPILE_DEFINITIONS 传递，命令行上看不到 -DQT_STATIC。）
set(_qt_is_static TRUE)
if(EXISTS "${QT6_INSTALL_PREFIX}/bin/Qt6Core.dll")
    set(_qt_is_static FALSE)
endif()
if(_qt_is_static)
    set(ELAWIDGETTOOLS_BUILD_STATIC_LIB ON CACHE BOOL "ElaWidgetTools 静态库" FORCE)
    message(STATUS "检测到静态 Qt：ElaWidgetTools 已强制为 STATIC 库")
else()
    set(ELAWIDGETTOOLS_BUILD_STATIC_LIB OFF CACHE BOOL "ElaWidgetTools 静态库" FORCE)
    message(STATUS "检测到动态 Qt：ElaWidgetTools 编译为 SHARED 库")
endif()

set(_fttml_cxx_standard_backup "${CMAKE_CXX_STANDARD}")
set(CMAKE_CXX_STANDARD 17)
add_subdirectory(third_party/ElaWidgetTools/ElaWidgetTools)
set(CMAKE_CXX_STANDARD "${_fttml_cxx_standard_backup}")

# ============================================================
# 5c. 引入 lyric 歌词解析库
#   当前锁定 1.8.0（gitlink 指向 third_party/LyricParser 的 commit）。
#   它的 CMakeLists 自己声明 cmake_minimum_required(3.20)、
#   add_library(lyric STATIC) 与 target_compile_features(PUBLIC cxx_std_23)，
#   不依赖父作用域提供编译标准；也不带 project() 以外的全局副作用，可直接引入。
# ============================================================
add_subdirectory(third_party/LyricParser)
message(STATUS "lyric 版本号（Major*1000+Minor+Patch）: ${LYRIC_VERSION_COMBINED}")

# 拼出 4 段式版本号：主版本 1.0.0 + lyric 组合版本（第四位，TWEAK），
# 然后生成 version.rc（资源里的 FILEVERSION / PRODUCTVERSION / 字符串版本）。
set(PROJECT_VERSION "${PROJECT_VERSION}.${LYRIC_VERSION_COMBINED}")
set(PROJECT_VERSION_TWEAK "${LYRIC_VERSION_COMBINED}")
message(STATUS "F-TTML-Tool version: ${PROJECT_VERSION}")
configure_file(version.rc.in version.rc @ONLY)

# ============================================================
# 6. Qt 6.7 兼容层（强制预包含）
#    上游 9 个 private 头用了 QPoint/QRect/QSize 却没 include 对应头文件，
#    Qt 6.6 靠间接包含侥幸通过，Qt 6.7 的头文件传递关系变了就编不过。
#    用 /FI 注入兼容头，避免修改 submodule 内的源码。
#    详细背景见 compat/ela_qt67_force_include.h 的文件头注释。
# ============================================================
set(_ela_force_include "${CMAKE_CURRENT_SOURCE_DIR}/compat/ela_qt67_force_include.h")
if(EXISTS "${_ela_force_include}")
    # 注意：这里故意只传文件名，靠 include 目录解析。
    # 若直接写 /FI"绝对路径"，CMake 会把双引号一起作为参数内容转义后交给 cl，
    # 路径里就多了一对字面引号，报 C1083 “无法打开包括文件: "F:/..."”。
    # 只用文件名就不存在路径含空格的问题。
    target_include_directories(ElaWidgetTools PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/compat")
    if(MSVC)
        target_compile_options(ElaWidgetTools PRIVATE /FIela_qt67_force_include.h)
    else()
        target_compile_options(ElaWidgetTools PRIVATE -include ela_qt67_force_include.h)
    endif()
    message(STATUS "已对 ElaWidgetTools 注入 Qt 6.7 兼容预包含头")
endif()

target_link_libraries(F-TTML-Tool PRIVATE
    Qt6::Widgets
    Qt6::Network         # 导入 → 从网络链接
    Ela::WidgetTools     # 上游通过 ALIAS 导出的名字
    LyricParser::lyric   # lyric 库的 ALIAS
    # ferrous_opencc：Rust 实现的 OpenCC 静态库，只用于繁简转换。
    # 该库的 CRT 标记为 MSVCRT（即 /MD），与静态 Qt 一致，不会撞 LNK2038。
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ferrous_opencc/ferrous_opencc.lib"
    ntdll.lib           # Rust 静态库的传递依赖，源项目同样显式链接
)

qt_finalize_executable(F-TTML-Tool)
