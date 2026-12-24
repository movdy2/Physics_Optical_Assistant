find_package(Qt6 REQUIRED COMPONENTS Widgets Svg PrintSupport Sql Multimedia)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

add_subdirectory(data)          # defines the phy104_data library (SQLite stores: bundled content + user state)

set(PHY104_UI_SOURCES
    ui/SimulationEvents.h ui/SoundManager.h
    ui/BasePage.ui ui/CalculatorKeypad.ui ui/ConstantsPage.ui ui/DashboardActivity.ui ui/DashboardPage.ui ui/DashboardTools.ui ui/DiagramOptions.ui ui/DiagramsPage.ui ui/EquationLabPage.ui ui/EquationRenderPanel.ui ui/EquationSourcePanel.ui ui/ExperimentActions.ui ui/ExperimentControlsPanel.ui ui/ExportPage.ui ui/Foldout.ui ui/HelpDialog.ui ui/KeyboardShortcutsDialog.ui ui/LabeledControl.ui ui/LensMirrorCenter.ui ui/MainWindow.ui ui/MarkdownWorkspace.ui ui/MathSolverPage.ui ui/ModeTabs.ui ui/ModelResultsContent.ui ui/NotesPage.ui ui/NoticeCard.ui ui/Panel.ui ui/RegisterView.ui ui/ReportPage.ui ui/ResultCard.ui ui/ScientificKeyboard.ui ui/SolverPage.ui ui/StudyHubPage.ui ui/UnitField.ui ui/UncertaintyInputs.ui ui/VirtualKeyboard.ui
    App.cpp
    ui/ThemeManager.cpp ui/NourElAin.cpp ui/Icons.cpp ui/Components.cpp ui/Plots.cpp ui/OpticsCanvases.cpp ui/SoundManager.cpp
    ui/AppContext.cpp ui/BasePage.cpp ui/ExperimentBase.cpp ui/ExperimentPages.cpp ui/ModelExperimentPages.cpp ui/ScientificKeyboard.cpp ui/EquationLabPage.cpp ui/DashboardPage.cpp ui/NotesPage.cpp ui/ExportService.cpp ui/RecentExportPanel.cpp ui/ExportPage.cpp ui/ReportPage.cpp ui/StudyHubPage.cpp ui/ThickLensPage.cpp
    ui/LatexRenderer.cpp ui/FormulaListDelegate.cpp ui/SvgDiagramView.cpp ui/DiagramsPage.cpp
    ui/MarkdownHighlighter.cpp ui/MarkdownWorkspace.cpp ui/MathSolverPage.cpp ui/VirtualKeyboard.cpp ui/SolverPage.cpp ui/ConstantsPage.cpp ui/LanguageManager.cpp ui/MainWindow.cpp ui/SliderRanges.cpp ui/Accessibility.cpp ui/Busy.cpp
)

# All widgets live in a library so the tests can build the very same application.
add_library(phy104_ui STATIC ${PHY104_UI_SOURCES})
target_include_directories(phy104_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/ui)
# No Qt6::Sql here on purpose: the UI names none of its symbols. It reaches the stores through
# phy104_data, which links Qt6::Sql PUBLIC, so the dependency is inherited without the UI being able
# to use SQL directly even if someone included a header by accident.
target_link_libraries(phy104_ui PUBLIC phy104_data phy104_core Qt6::Widgets Qt6::Svg Qt6::PrintSupport Qt6::Multimedia)
phy104_enable_warnings(phy104_ui STRICT)

add_executable(PHY104OpticalAssistant main.cpp ../assets/assets.qrc)
target_link_libraries(PHY104OpticalAssistant PRIVATE phy104_ui)      # version.h comes from phy104_core's include path
phy104_enable_warnings(PHY104OpticalAssistant STRICT)

# Install the app beside its built-in content: main.cpp resolves data/content.sqlite3 from the executable directory.
install(TARGETS PHY104OpticalAssistant RUNTIME DESTINATION bin)
install(DIRECTORY ${CMAKE_SOURCE_DIR}/data DESTINATION bin)
install(DIRECTORY ${CMAKE_SOURCE_DIR}/assets/sounds/ DESTINATION bin/assets/sounds)
install(FILES ${CMAKE_SOURCE_DIR}/packaging/linux/phy104-optical-assistant.desktop
        DESTINATION share/applications RENAME io.github.movdy2.PhysicsOpticalAssistant.desktop)
install(FILES ${CMAKE_SOURCE_DIR}/assets/icons/phy104-optical-assistant.svg
        DESTINATION share/icons/hicolor/scalable/apps RENAME phy104-optical-assistant.svg)
install(FILES ${CMAKE_SOURCE_DIR}/assets/icons/phy104-optical-assistant.png
        DESTINATION share/icons/hicolor/512x512/apps RENAME phy104-optical-assistant.png)

# Copy the content database next to the executable
add_custom_command(TARGET PHY104OpticalAssistant POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/data $<TARGET_FILE_DIR:PHY104OpticalAssistant>/data)

# Sound clips are optional assets loaded from the executable's sibling assets/sounds directory.
# Build the copy target whenever the app is built so adding/replacing a WAV needs no relink.
file(GLOB PHY104_SOUND_ASSET_FILES CONFIGURE_DEPENDS LIST_DIRECTORIES false
     "${CMAKE_SOURCE_DIR}/assets/sounds/*")
if(CMAKE_CONFIGURATION_TYPES)
    set(PHY104_APP_RUNTIME_DIR "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>")
else()
    set(PHY104_APP_RUNTIME_DIR "${CMAKE_CURRENT_BINARY_DIR}")
endif()
add_custom_target(phy104_copy_sound_assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/assets/sounds" "${PHY104_APP_RUNTIME_DIR}/assets/sounds"
    DEPENDS ${PHY104_SOUND_ASSET_FILES}
    COMMENT "Copying optional sound effects beside the application")
add_dependencies(PHY104OpticalAssistant phy104_copy_sound_assets)

if(WIN32)
    # Embed the same selected logo in the executable so Explorer, the taskbar and shortcuts agree.
    configure_file(${CMAKE_SOURCE_DIR}/assets/icons/phy104-optical-assistant.rc.in
                   ${CMAKE_CURRENT_BINARY_DIR}/phy104-optical-assistant.rc @ONLY)
    target_sources(PHY104OpticalAssistant PRIVATE
                   ${CMAKE_CURRENT_BINARY_DIR}/phy104-optical-assistant.rc)
    set_target_properties(PHY104OpticalAssistant PROPERTIES WIN32_EXECUTABLE ON)
endif()
