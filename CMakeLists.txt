cmake_minimum_required(VERSION 3.20)

project(redasm-gui)

include(GNUInstallDirs)

if(NOT TARGET redasm::redasm)
    find_package(redasm REQUIRED)
endif()

include(cmake/Dependencies.cmake)
setup_dependencies()

qt_add_executable(${PROJECT_NAME})

qt_add_resources(${PROJECT_NAME} "resources"
    PREFIX /

    FILES
        res/fonts/FontAwesomeBrands6.otf
        res/fonts/FontAwesomeSolid6.otf
        res/themes/light.json
        res/themes/dark.json
        res/about_logo_dark.png
        res/about_logo.png
        res/logo_dark.png
        res/logo.png
)

include(cmake/Compiler.cmake)
setup_compiler(${PROJECT_NAME})

target_sources(${PROJECT_NAME} 
    PRIVATE
        res/windows/resources.rc

    PRIVATE
        src/delegates/editable.cpp
        src/delegates/recentfiles.cpp
        src/delegates/referencesfrom.cpp
        src/dialogs/about.cpp
        src/dialogs/analyzer.cpp
        src/dialogs/branch.cpp
        src/dialogs/callgraph.cpp
        src/dialogs/candidates.cpp
        src/dialogs/decoder.cpp
        src/dialogs/detail.cpp
        src/dialogs/devgraphs.cpp
        src/dialogs/flc.cpp
        src/dialogs/goto.cpp
        src/dialogs/input.cpp
        src/dialogs/memorymap.cpp
        src/dialogs/patch.cpp
        src/dialogs/rebase.cpp
        src/dialogs/referencesfrom.cpp
        src/dialogs/segmentregs.cpp
        src/dialogs/settings.cpp
        src/dialogs/table.cpp
        src/dialogs/typedefs.cpp
        src/dialogs/types.cpp
        src/hexview/flagsbuffer.cpp
        src/hexview/flagsdelegate.cpp
        src/models/container.cpp
        src/models/editable.cpp
        src/models/externals.cpp
        src/models/loaderoptions.cpp
        src/models/functions.cpp
        src/models/mappings.cpp
        src/models/problems.cpp
        src/models/recentfiles.cpp
        src/models/referencesfrom.cpp
        src/models/referencesto.cpp
        src/models/segmentregs.cpp
        src/models/segments.cpp
        src/models/strings.cpp
        src/models/symbols.cpp
        src/models/symbolsfilter.cpp
        src/models/typedefs.cpp
        src/models/typedefsfilter.cpp
        src/support/actions.cpp
        src/support/fontawesome.cpp
        src/support/scheduler.cpp
        src/support/settings.cpp
        src/support/surfacerenderer.cpp
        src/support/surfacetarget.cpp
        src/support/syntaxhighlighter.cpp
        src/support/themeprovider.cpp
        src/support/utils.cpp
        src/views/callgraph/graph.cpp
        src/views/callgraph/node.cpp
        src/views/graph/node.cpp
        src/views/graph/view.cpp
        src/views/split/view.cpp
        src/views/split/widget.cpp
        src/views/surface/graph/node.cpp
        src/views/surface/graph/view.cpp
        src/views/surface/hex.cpp
        src/views/surface/listing.cpp
        src/views/surface/path.cpp
        src/views/surface/popup.cpp
        src/views/surface/split.cpp
        src/views/surface/view.cpp
        src/views/context.cpp
        src/views/dashboard.cpp
        src/views/log.cpp
        src/views/welcome.cpp
        src/widgets/scroll/qscrollarea64.cpp
        src/widgets/scroll/qscrollbar64.cpp
        src/widgets/editablelistview.cpp
        src/widgets/feedbackpushbutton.cpp
        src/widgets/feedbacktoolbutton.cpp
        src/main.cpp
        src/mainwindow.cpp
        src/statusbar.cpp
)

target_compile_definitions(${PROJECT_NAME}
    PRIVATE
      SHARED_OBJECT_EXT="${CMAKE_SHARED_LIBRARY_SUFFIX}"
      $<$<NOT:$<BOOL:${WIN32}>>:REDASM_PLUGIN_DIR="${CMAKE_INSTALL_FULL_LIBDIR}/redasm/plugins">
)

target_include_directories(${PROJECT_NAME}
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

target_link_libraries(${PROJECT_NAME}
    PUBLIC
        Qt6::Widgets
        redasm::redasm
        QHexView
)

set_target_properties(${PROJECT_NAME}
    PROPERTIES
        WIN32_EXECUTABLE ON
        MACOSX_BUNDLE ON
        MACOSX_BUNDLE_BUNDLE_NAME "REDasm"
)

if(CMAKE_BUILD_TYPE MATCHES "Debug")
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/lsan.supp")
        configure_file(
            "${CMAKE_CURRENT_SOURCE_DIR}/lsan.supp"
            "${CMAKE_CURRENT_BINARY_DIR}/lsan.supp"
            COPYONLY
        )
    endif()

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/asan.supp")
        configure_file(
            "${CMAKE_CURRENT_SOURCE_DIR}/asan.supp"
            "${CMAKE_CURRENT_BINARY_DIR}/asan.supp"
            COPYONLY
        )
    endif()

    target_compile_definitions(${PROJECT_NAME} 
        PRIVATE
            ASAN_SUPP_PATH="${CMAKE_CURRENT_BINARY_DIR}/asan.supp"
            LSAN_SUPP_PATH="${CMAKE_CURRENT_BINARY_DIR}/lsan.supp"
    )
endif()


install(TARGETS ${PROJECT_NAME}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        BUNDLE DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(NOT WIN32 AND NOT APPLE)
    install(FILES res/dev.redasm.redasm.desktop
            DESTINATION share/applications
    )

    install(FILES res/dev.redasm.redasm.metainfo.xml
            DESTINATION share/metainfo
    )

    install(FILES res/logo.png
            DESTINATION share/icons/hicolor/256x256/apps
            RENAME redasm.png
    )
endif()
