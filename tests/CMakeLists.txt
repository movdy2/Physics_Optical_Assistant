# The Arabic catalog ships in data/content.sqlite3 (translations table); data_tests holds every
# catalog, glossary and theme invariant. There is no generator to run anymore.

add_executable(test_core test_core.cpp)
target_link_libraries(test_core PRIVATE phy104_core)
phy104_enable_warnings(test_core)
add_test(NAME core_tests COMMAND test_core)

# Pure-physics unit tests (no Qt, no test framework): Snell's law, lenses,
# wave interference, thin films, gratings, Michelson interferometer.
add_executable(test_physics test_physics.cpp)
target_link_libraries(test_physics PRIVATE phy104_core)
phy104_enable_warnings(test_physics)
add_test(NAME physics_tests COMMAND test_physics)

# Layering guard: no Qt, no widgets. Reads the tracked sources and fails when src/ui names a
# SQL type or src/core reaches for Qt or another layer. The build only implies these
# boundaries (see docs/ARCHITECTURE.md, "What is genuinely enforced"), so this test is what
# actually enforces them — and it names the offending file and line.
add_executable(test_layering test_layering.cpp)
phy104_enable_warnings(test_layering)
add_test(NAME layering_tests COMMAND test_layering "${CMAKE_SOURCE_DIR}")

# The Pages source also works without Node; when available, check guide links and the language switcher.
find_program(PHY104_NODE_EXECUTABLE NAMES node nodejs)
if(PHY104_NODE_EXECUTABLE)
    add_test(NAME site_tests COMMAND "${PHY104_NODE_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_site.js")
endif()

# Citation guard: the docs cite the source by `path:line`, and those numbers drift whenever the
# file above them changes. A stale citation reads as verified and sends the next reader to a line
# that says something else, which this repository has shipped twice. Skipped when configure found
# no Lua, so a machine without one still builds and tests rather than failing for a doc check.
if(PHY104_LUA_EXECUTABLE)
    add_test(NAME citation_tests
             COMMAND "${PHY104_LUA_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/verify_doc_citations.lua"
                     --root "${CMAKE_SOURCE_DIR}" --name)

    # Symbol groups, line lists, commit prefixes and git responses, including Lua 5.1 on Windows.
    add_test(NAME citation_guard_tests
             COMMAND "${PHY104_LUA_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_doc_citations.lua"
                     --root "${CMAKE_SOURCE_DIR}")

    # A shallow checkout cannot distinguish an unknown commit from an old one it has not fetched.
    # Such a checkout reports an explicit CTest skip (77), never a false pass. The Linux Qt 6
    # job uses fetch-depth: 0 and runs it before compiling, so its green run always includes it.
    add_test(NAME commit_citation_tests
             COMMAND "${PHY104_LUA_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/verify_doc_citations.lua"
                     --root "${CMAKE_SOURCE_DIR}" --commits)
    set_tests_properties(commit_citation_tests PROPERTIES SKIP_RETURN_CODE 77)

    # The metadata reader CMake uses when the sqlite3 CLI is absent. `data_tests` checks the same
    # rows through Qt's SQL driver, so this pins the other half: that the file-format reader used at
    # configure time agrees with a real SQL parser. It reads the whole meta table and compares it to
    # a snapshot taken from the database, so a schema or format change that broke the reader would
    # fail here instead of surfacing as a release built with the wrong version.
    add_test(NAME sqlite_meta_reader_tests
             COMMAND "${PHY104_LUA_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_sqlite_meta_reader.lua"
                     --root "${CMAKE_SOURCE_DIR}")

    # Every unit string the content database ships must be one `phy104::Units::toSI` converts (or
    # the named optics-only D exception). A former `value_or(1.0)` made unknown SI-looking words
    # silently convert as 1; Equation Lab now caches validated factors, while this reads the live
    # database so a new spelling still fails on the day it lands rather than drifting from the table.
    add_test(NAME shipped_units_tests
             COMMAND "${PHY104_LUA_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_shipped_units.lua"
                     --root "${CMAKE_SOURCE_DIR}")

    # The project worklist is intentionally open-only: completed checklist items are removed,
    # with Git preserving their history. Catch accidental checked-off items in the documentation.
    add_test(NAME project_todo_open_items_test
             COMMAND "${PHY104_LUA_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_project_todo.lua"
                     --root "${CMAKE_SOURCE_DIR}")

    # The architecture metrics port checks comment/string masking on fixtures and measures the
    # tracked source tree. These commands need Git's tracked paths.
    if(EXISTS "${CMAKE_SOURCE_DIR}/.git")
        add_test(NAME architecture_metrics_tests
                 COMMAND "${PHY104_LUA_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_architecture_metrics.lua"
                         --root "${CMAKE_SOURCE_DIR}")
        add_test(NAME architecture_metrics_cli_test
                 COMMAND "${PHY104_LUA_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/architecture_metrics.lua")
    endif()
endif()

# Real JSON files + round-trip test of every formula (needs the Qt data layer)
if(TARGET phy104_data)
    add_executable(test_data test_data.cpp)
    target_link_libraries(test_data PRIVATE phy104_data phy104_core)
    phy104_enable_warnings(test_data)
    target_compile_definitions(test_data PRIVATE DATA_DIR="${CMAKE_SOURCE_DIR}/data" SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME data_tests COMMAND test_data)
endif()

# UI-level checks: LaTeX renderer, SVG diagrams, theme, fonts, Markdown highlighter (offscreen, no window)
if(TARGET phy104_ui)
    find_package(Qt6 REQUIRED COMPONENTS Widgets Svg PrintSupport)
    add_executable(test_ui test_ui.cpp ${CMAKE_SOURCE_DIR}/assets/assets.qrc)
    set_target_properties(test_ui PROPERTIES AUTORCC ON)
    target_link_libraries(test_ui PRIVATE phy104_ui)
    phy104_enable_warnings(test_ui)
    target_compile_definitions(test_ui PRIVATE
        DATA_DIR="${CMAKE_SOURCE_DIR}/data" SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME ui_tests COMMAND test_ui)
    set_tests_properties(ui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

# Clicks and key presses on the real application (offscreen)
if(TARGET phy104_ui)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(test_interaction test_interaction.cpp ${CMAKE_SOURCE_DIR}/assets/assets.qrc)
    set_target_properties(test_interaction PROPERTIES AUTOMOC ON AUTORCC ON)
    target_link_libraries(test_interaction PRIVATE phy104_ui Qt6::Test)
    phy104_enable_warnings(test_interaction)
    target_compile_definitions(test_interaction PRIVATE DATA_DIR="${CMAKE_SOURCE_DIR}/data" SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME interaction_tests COMMAND test_interaction)
    # Keep the QtTest per-function watchdog separate from CTest's whole-binary timeout. The
    # interaction binary has several slow full-app sweeps; when both limits were 600 s, CTest
    # killed the suite before QtTest could say whether one function had stalled or the full suite
    # simply needed more time. Give the normal suite 20 minutes while capping any one function at
    # 10 minutes. Sanitizer instrumentation needs a larger budget, with a 30-minute function cap
    # and a 90-minute suite cap; CI sanitizer runs exceeded the previous 40- and 60-minute limits
    # as full-app interaction coverage grew.
    set(interaction_suite_timeout 1200)
    set(interaction_function_timeout 600)
    if(CMAKE_CXX_FLAGS MATCHES "-fsanitize")
        set(interaction_suite_timeout 5400)
        set(interaction_function_timeout 1800)
    endif()
    set_tests_properties(interaction_tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QTEST_FUNCTION_TIMEOUT=${interaction_function_timeout}000"
        TIMEOUT ${interaction_suite_timeout})

    # Keep the localization timeout and replacement-precedence regressions visible on their own,
    # even if a later function in the full interaction suite fails or times out.
    add_test(NAME interaction_language_fallback_tests COMMAND test_interaction
        builtinStarterNotesTranslateButUserContentStaysUntouched
        embeddedFallbackKeepsLongestOverlappingMatchFirst)
    set_tests_properties(interaction_language_fallback_tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QTEST_FUNCTION_TIMEOUT=${interaction_function_timeout}000"
        TIMEOUT ${interaction_suite_timeout})

    # Keep the Study Hub math-cell overlap regression visible even if a later interaction test fails.
    add_test(NAME interaction_study_hub_constants_tests COMMAND test_interaction
        studyHubBrewsterConstantsDoNotDoublePaintTheirValues)
    set_tests_properties(interaction_study_hub_constants_tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QTEST_FUNCTION_TIMEOUT=${interaction_function_timeout}000"
        TIMEOUT 300)

    # Pin Study Hub's first-visible responsive layout independently of later, slower interactions.
    add_test(NAME interaction_study_hub_visibility_tests COMMAND test_interaction
        studyHubRechecksItsChapterLayoutWheneverItBecomesVisible)
    set_tests_properties(interaction_study_hub_visibility_tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QTEST_FUNCTION_TIMEOUT=${interaction_function_timeout}000"
        TIMEOUT 300)

    # Pin the shared full-height Results surface on every traditional and model experiment page.
    add_test(NAME interaction_results_surface_tests COMMAND test_interaction
        experimentResultsPanelsUseTheFullHeightSharedTemplate)
    set_tests_properties(interaction_results_surface_tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QTEST_FUNCTION_TIMEOUT=${interaction_function_timeout}000"
        TIMEOUT 300)

    # A compact Prism calculation should immediately reveal the answer instead of leaving it in a hidden tab.
    add_test(NAME interaction_prism_results_visibility_tests COMMAND test_interaction
        prismCalculationOpensTheResultsTabOnCompactWindows)
    set_tests_properties(interaction_prism_results_visibility_tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QTEST_FUNCTION_TIMEOUT=${interaction_function_timeout}000"
        TIMEOUT 300)

    # Keep the redesigned responsive dashboard and wavelength-colored Michelson inset independently runnable.
    add_test(NAME interaction_dashboard_layout_tests COMMAND test_interaction
        dashboardOverviewStartsAtTheTopOfItsScrollableWorkspace
        dashboardUsesAResponsiveExperimentGridAndSessionWorkspace
        dashboardCardsAndButtonsNavigate
        dashboardBrowseListsAllElevenExperiments
        dashboardActivityRowsShowFullTextAndStatusColours
        arabicLayoutMirrorsShellAndBundledFontCoversArabic
        dashboardComparesAndDeletesSavedRuns)
    set_tests_properties(interaction_dashboard_layout_tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QTEST_FUNCTION_TIMEOUT=${interaction_function_timeout}000"
        TIMEOUT 300)

    add_test(NAME interaction_michelson_fringe_view_tests COMMAND test_interaction
        michelsonCircularFringeInsetScalesAndFollowsWavelength)
    set_tests_properties(interaction_michelson_fringe_view_tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QTEST_FUNCTION_TIMEOUT=${interaction_function_timeout}000"
        TIMEOUT 300)

    add_test(NAME interaction_notes_workspace_tests COMMAND test_interaction
        notesLayoutExpandsEditorAndKeepsLongNotesReadable
        notesModesPreserveScrollAndSplitNeverClips
        notesKeyboardOpenCloseKeepsLayoutAndAvoidsNestedDelimiters
        notesEditableTitleSaveStatusCountsAndAllFormulas)
    set_tests_properties(interaction_notes_workspace_tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QTEST_FUNCTION_TIMEOUT=${interaction_function_timeout}000"
        TIMEOUT 300)

    add_test(NAME post_v6_ui_optics_regression_tests COMMAND test_interaction
        modeTabsMaintainUniformFortyPixelHeight
        experimentDiagramsAndChartsMaintainAspectRatioLock
        experimentUiCarriesNoScaleOrSchematicDisclaimers
        newtonRingsVectorRenderStaysSmoothAtOneXAndTwoXDpr
        lightSourceSelectorSyncsWavelengthAndRendersWhiteLight)
    set_tests_properties(post_v6_ui_optics_regression_tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QTEST_FUNCTION_TIMEOUT=${interaction_function_timeout}000"
        TIMEOUT 300)
endif()
