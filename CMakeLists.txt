# Top-level CMake build and installer configuration for the keyboard/mouse-only project.
# Configures compilation and dependencies

# Requires CMake 3.22 or newer
cmake_minimum_required(VERSION 3.22)
# Defines the project name, version and languages
project(AbyssDaughter VERSION 0.1.0 LANGUAGES C CXX)
# Requests C++17
set(CMAKE_CXX_STANDARD 17)
# Prevents falling back to an older C++ standard
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Disables compiler-specific language extensions where supported
set(CMAKE_CXX_EXTENSIONS OFF)
# Defines the default executable output directory
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

# Checks that the required libraries exist before attempting to build the project.
# Cache PATH allows a developer to override the bundled dependency directory.
set(ABYSS_DEPS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/lib" CACHE PATH "Folder containing SFML and box2d source directories")
# Fail during configuration with a useful message if either source tree is missing.
if(NOT EXISTS "${ABYSS_DEPS_ROOT}/SFML/CMakeLists.txt" OR NOT EXISTS "${ABYSS_DEPS_ROOT}/box2d/CMakeLists.txt")
    message(FATAL_ERROR "Missing dependencies. Copy lib/SFML and lib/box2d from lab_8-reference (SFML 2.6.2, Box2D 3.1.1), or set ABYSS_DEPS_ROOT to its lib directory.")
endif()

# Configure dependency build options before adding the library subdirectories.
# Static SFML/Box2D libraries reduce game-library DLL distribution requirements.
# FORCE updates the cached choice even when reconfiguring an existing build directory.
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Static game dependencies" FORCE)
# Graphics and window modules are needed by the game; audio/network are not used.
set(SFML_BUILD_GRAPHICS ON CACHE BOOL "" FORCE)
set(SFML_BUILD_WINDOW ON CACHE BOOL "" FORCE)
set(SFML_BUILD_AUDIO OFF CACHE BOOL "Audio not used in this prototype" FORCE)
set(SFML_BUILD_NETWORK OFF CACHE BOOL "Offline game" FORCE)
# Avoid building SFML examples, documentation or its test suite.
set(SFML_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SFML_BUILD_DOC OFF CACHE BOOL "" FORCE)
set(SFML_BUILD_TEST_SUITE OFF CACHE BOOL "" FORCE)
# Use the dynamic MSVC standard/runtime library consistently; static game libraries do not eliminate every DLL dependency.
set(SFML_USE_STATIC_STD_LIBS OFF CACHE BOOL "Use MSVC runtime consistently" FORCE)

# Add Box2D dependency 
# First argument: directory containing dependency source code.
# Second argument: location for generated dependency build files.
# EXCLUDE_FROM_ALL	Excludes unrelated dependency targets from the default parent build
add_subdirectory("${ABYSS_DEPS_ROOT}/box2d" "${CMAKE_BINARY_DIR}/deps/box2d" EXCLUDE_FROM_ALL)

# Add SFML dependency
add_subdirectory("${ABYSS_DEPS_ROOT}/SFML" "${CMAKE_BINARY_DIR}/deps/SFML" EXCLUDE_FROM_ALL)

# Define the game executable and its four C++ translation units.
add_executable(AbyssDaughter src/main.cpp src/Game.cpp src/Physics.cpp src/Settings.cpp)
# Link the graphics and physics targets; SFML graphics also brings in window/system dependencies.
target_link_libraries(AbyssDaughter PRIVATE sfml-graphics box2d)
# Visual Studio generator debugger working directory (other generators may ignore this property).
set_target_properties(AbyssDaughter PROPERTIES VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:AbyssDaughter>")
# Apply compiler-specific options only when using MSVC.
# Enable warnings
if(MSVC)
    # /W4 enables high warning levels; /utf-8 selects UTF-8 source and execution encodings.
    target_compile_options(AbyssDaughter PRIVATE /W4 /utf-8)
    # Disable the min/max macros defined by Windows headers, which conflict with std::min and std::max.
    target_compile_definitions(AbyssDaughter PRIVATE NOMINMAX)
endif()

# Install the game executable at the root of the package.
install(TARGETS AbyssDaughter RUNTIME DESTINATION .)
# Install the MSVC release runtime beside the executable; Windows 11 supplies UCRT.
if(MSVC)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION .)
    # CMake locates redistributable runtime files for inclusion in the package when available.
    include(InstallRequiredSystemLibraries)
endif()

# Configures the CPack packaging system to create an installer for the game.
# Metadata and output filename used by CPack.
set(CPACK_PACKAGE_NAME "Abyss Daughter")
set(CPACK_PACKAGE_VENDOR "Group P")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_FILE_NAME "AbyssDaughter-${PROJECT_VERSION}-win64")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "Abyss Daughter")
# Request an uninstall of an existing installation before installing a replacement.
set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
set(CPACK_NSIS_DISPLAY_NAME "Abyss Daughter")
set(CPACK_NSIS_PACKAGE_NAME "Abyss Daughter")
# Executable is installed at the package root, rather than a bin subdirectory.
set(CPACK_NSIS_EXECUTABLES_DIRECTORY ".")
# Executable/name pair used for installer shortcuts.
set(CPACK_PACKAGE_EXECUTABLES "AbyssDaughter;Abyss Daughter")
# Offer to launch the installed game from the NSIS finish page.
set(CPACK_NSIS_MUI_FINISHPAGE_RUN "AbyssDaughter.exe")

# Configures the CPack generator based on the target platform.
if(WIN32)
    # NSIS produces a Windows installer when the NSIS toolchain is installed.
    set(CPACK_GENERATOR NSIS)
else()
    # Use a ZIP package instead on other platforms.
    set(CPACK_GENERATOR ZIP)
endif()
# Generate the CPack configuration used by the cpack command; this does not build an installer automatically.
include(CPack)
