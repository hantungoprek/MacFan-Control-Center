cmake_minimum_required(VERSION 3.21)

project(MacBookFanControlCenter
    VERSION 0.1.0
    DESCRIPTION "Free and open-source fan monitoring and control for Intel MacBooks (macOS & Windows Boot Camp)"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

option(MBFCC_BUILD_TESTS "Build unit and integration tests" ON)
option(MBFCC_ENABLE_MOCK_BACKEND "Allow mock hardware backend for simulation and testing" ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)
if(MBFCC_BUILD_TESTS)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    enable_testing()
endif()

# ---------------------------------------------------------------------------
# Core Library (Platform-independent business logic, models, safety)
# ---------------------------------------------------------------------------
add_library(mbfcc_core STATIC
    Core/Diagnostics/DiagnosticLogger.h
    Core/Diagnostics/DiagnosticLogger.cpp
    Core/Sensors/SensorTypes.h
    Core/Sensors/SensorModel.h
    Core/Sensors/SensorModel.cpp
    Core/FanEngine/FanTypes.h
    Core/FanEngine/FanModel.h
    Core/FanEngine/FanModel.cpp
    Core/FanCurve/FanCurveTypes.h
    Core/FanCurve/FanCurveEngine.h
    Core/FanCurve/FanCurveEngine.cpp
    Core/Safety/SafetyController.h
    Core/Safety/SafetyController.cpp
    Core/Profiles/FanProfile.h
    Core/Profiles/ProfileManager.h
    Core/Profiles/ProfileManager.cpp
    Core/FanEngine/FanEngine.h
    Core/FanEngine/FanEngine.cpp
)

target_include_directories(mbfcc_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(mbfcc_core PUBLIC
    Qt6::Core
)

# ---------------------------------------------------------------------------
# Hardware Abstraction & Platform Backends
# ---------------------------------------------------------------------------
set(MBFCC_HARDWARE_SOURCES
    Hardware/Common/IHardwareBackend.h
    Hardware/Common/BackendCapabilities.h
    Hardware/Common/MockHardwareBackend.h
    Hardware/Common/MockHardwareBackend.cpp
    Hardware/Common/BackendFactory.h
    Hardware/Common/BackendFactory.cpp
)

if(APPLE)
    list(APPEND MBFCC_HARDWARE_SOURCES
        Hardware/macOS/AppleSMC/AppleSMCClient.h
        Hardware/macOS/AppleSMC/AppleSMCClient.cpp
        Hardware/macOS/IOKit/MacOSHardwareBackend.h
        Hardware/macOS/IOKit/MacOSHardwareBackend.cpp
    )
elseif(WIN32)
    list(APPEND MBFCC_HARDWARE_SOURCES
        Hardware/Windows/BootCamp/BootCampProbe.h
        Hardware/Windows/BootCamp/BootCampProbe.cpp
        Hardware/Windows/BootCamp/WindowsSmcBridgeClient.h
        Hardware/Windows/BootCamp/WindowsSmcBridgeClient.cpp
        Hardware/Windows/BootCamp/WindowsBootCampBackend.h
        Hardware/Windows/BootCamp/WindowsBootCampBackend.cpp
    )
endif()

add_library(mbfcc_hardware STATIC ${MBFCC_HARDWARE_SOURCES})

target_include_directories(mbfcc_hardware PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(mbfcc_hardware PUBLIC
    mbfcc_core
    Qt6::Core
)

if(APPLE)
    find_library(IOKIT_LIBRARY IOKit REQUIRED)
    find_library(COREFOUNDATION_LIBRARY CoreFoundation REQUIRED)
    target_link_libraries(mbfcc_hardware PUBLIC
        ${IOKIT_LIBRARY}
        ${COREFOUNDATION_LIBRARY}
    )
elseif(WIN32)
    target_link_libraries(mbfcc_hardware PUBLIC
        advapi32
        setupapi
    )
endif()

# ---------------------------------------------------------------------------
# Qt 6 Desktop UI Application
# ---------------------------------------------------------------------------
add_executable(MacBookFanControlCenter
    UI/main.cpp
    UI/MainWindow.h
    UI/MainWindow.cpp
    UI/Dashboard/DashboardWidget.h
    UI/Dashboard/DashboardWidget.cpp
    UI/FanControl/FanControlWidget.h
    UI/FanControl/FanControlWidget.cpp
    UI/FanCurve/FanCurveChartWidget.h
    UI/FanCurve/FanCurveChartWidget.cpp
    UI/FanCurve/FanCurveWidget.h
    UI/FanCurve/FanCurveWidget.cpp
    UI/Sensors/SensorsWidget.h
    UI/Sensors/SensorsWidget.cpp
    UI/Profiles/ProfilesWidget.h
    UI/Profiles/ProfilesWidget.cpp
    UI/Settings/DiagnosticsWidget.h
    UI/Settings/DiagnosticsWidget.cpp
)

target_link_libraries(MacBookFanControlCenter PRIVATE
    mbfcc_core
    mbfcc_hardware
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
)

if(WIN32)
    set_target_properties(MacBookFanControlCenter PROPERTIES
        WIN32_EXECUTABLE TRUE
    )
elseif(APPLE)
    set_target_properties(MacBookFanControlCenter PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_BUNDLE_NAME "MacBook Fan Control Center"
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.mbfcc.MacBookFanControlCenter"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    )
endif()

# ---------------------------------------------------------------------------
# CLI Diagnostic Utility (Read-Only Hardware & Backend Probe)
# ---------------------------------------------------------------------------
add_executable(mbfcc_diag
    Services/DiagnosticsCli/main.cpp
)

target_link_libraries(mbfcc_diag PRIVATE
    mbfcc_core
    mbfcc_hardware
    Qt6::Core
)

# ---------------------------------------------------------------------------
# Unit and Integration Tests
# ---------------------------------------------------------------------------
if(MBFCC_BUILD_TESTS)
    add_executable(mbfcc_core_tests
        Tests/Core/TestCoreAndSafety.cpp
    )
    target_link_libraries(mbfcc_core_tests PRIVATE
        mbfcc_core
        mbfcc_hardware
        Qt6::Core
        Qt6::Test
    )
    add_test(NAME CoreAndSafetyTests COMMAND mbfcc_core_tests)

    add_executable(mbfcc_integration_tests
        Tests/Integration/TestFanEngineIntegration.cpp
    )
    target_link_libraries(mbfcc_integration_tests PRIVATE
        mbfcc_core
        mbfcc_hardware
        Qt6::Core
        Qt6::Test
    )
    add_test(NAME FanEngineIntegrationTests COMMAND mbfcc_integration_tests)
endif()
