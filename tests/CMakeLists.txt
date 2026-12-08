# Translation catalog drift: assets/i18n/ar.json must be what tools/i18n/build_catalog.lua generates
# from assets/i18n/src/*.json, and no catalog key may be left without a reference in the sources.
# Lua 5.3 or newer is needed for this check only; the application build never runs the generator.
# The script uses the standard library alone, so a plain interpreter is enough.
find_program(PHY104_LUA_EXECUTABLE NAMES lua5.4 lua54 lua5.3 lua53 lua)
if(PHY104_LUA_EXECUTABLE)
    add_test(NAME i18n_catalog_drift
             COMMAND ${PHY104_LUA_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/i18n/build_catalog.lua --check)
    # Arabic terminology: the catalog sources must use the terms of docs/ARABIC_GLOSSARY.md and none
    # of the forms its "Avoid" column lists.
    add_test(NAME i18n_glossary_terms
             COMMAND ${PHY104_LUA_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/i18n/check_glossary.lua)
else()
    message(STATUS "Lua not found: the i18n_catalog_drift and i18n_glossary_terms tests are not registered")
endif()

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
        DATA_DIR="${CMAKE_SOURCE_DIR}/data" ASSETS_DIR="${CMAKE_SOURCE_DIR}/assets" SOURCE_DIR="${CMAKE_SOURCE_DIR}")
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
    # Real-window interactions are slowest under ASan/UBSan; allow the instrumented suite to complete.
    set(interaction_test_timeout 600)
    if(CMAKE_CXX_FLAGS MATCHES "-fsanitize")
        set(interaction_test_timeout 1800)
    endif()
    # Qt gives every test function its own 300 s watchdog, and one function that crosses it aborts
    # the whole binary — so a runner that is merely slow fails the suite without naming an assertion.
    # That has happened twice on this suite (arabicInterfaceHasNoUnlistedUntranslatedLabels and
    # chapterFilterIsLocalized, each at 301 s on a run where the same binary finished in 258 s).
    # The CTest timeout above is the budget that matters; let a single slow function spend it.
    set_tests_properties(interaction_tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QTEST_FUNCTION_TIMEOUT=${interaction_test_timeout}000"
        TIMEOUT ${interaction_test_timeout})
endif()
