find_package(Qt6 REQUIRED COMPONENTS Core Sql)

add_library(phy104_data STATIC SqliteContent.cpp BundledContent.cpp LegacyJson.cpp Preferences.cpp SqliteUserStore.cpp SqliteSettings.cpp)
target_include_directories(phy104_data PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(phy104_data PUBLIC phy104_core Qt6::Core Qt6::Sql)
phy104_enable_warnings(phy104_data STRICT)
