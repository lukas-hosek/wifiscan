cmake_minimum_required(VERSION 3.22)
project(wifiscan CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Symlink compile_commands.json into the project root so IntelliSense picks it up
# without requiring a manual copy after every configure.
file(CREATE_LINK
	"${CMAKE_BINARY_DIR}/compile_commands.json"
	"${CMAKE_SOURCE_DIR}/compile_commands.json"
	SYMBOLIC
)

# Optimised by default: at -O0 the HackRF FFTs alone take most of a core. Debug info stays for gdb.
if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

option(WIFISCAN_ENABLE_GUI "Build the ImGui graphical UI (--gui)" ON)
option(WIFISCAN_ENABLE_RF "Build HackRF spectrum sweeping (the GUI's Spectrum+RF mode)" ON)

# The GUI is the only front-end that shows RF data.
if(WIFISCAN_ENABLE_RF AND NOT WIFISCAN_ENABLE_GUI)
	message(STATUS "WIFISCAN_ENABLE_RF needs WIFISCAN_ENABLE_GUI; building without HackRF support")
	set(WIFISCAN_ENABLE_RF OFF)
endif()

find_package(PkgConfig REQUIRED)
pkg_check_modules(NL3     REQUIRED IMPORTED_TARGET libnl-3.0)
pkg_check_modules(NL_GENL REQUIRED IMPORTED_TARGET libnl-genl-3.0)

set(FTXUI_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(FTXUI_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(FTXUI_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/ftxui)

set(FMT_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/fmt)

add_executable(wifiscan
	src/main.cpp
	src/wifi/Network.cpp
	src/wifi/ChannelPlan.cpp
	src/wifi/NL80211Scanner.cpp
	src/tui/Theme.cpp
	src/utils/TextUtil.cpp
	src/utils/RateMeter.cpp
	src/tui/SpectrumPanel.cpp
	src/tui/NetworkTablePanel.cpp
	src/non_interactive/App.cpp
	src/tui/StatusBarPanel.cpp
	src/tui/App.cpp
)

target_include_directories(wifiscan PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(wifiscan PRIVATE
	PkgConfig::NL3 PkgConfig::NL_GENL
	ftxui::component ftxui::dom ftxui::screen
	fmt::fmt
)
target_compile_options(wifiscan PRIVATE -Wall -Wextra -Wpedantic)

if(WIFISCAN_ENABLE_GUI)
	pkg_check_modules(GLFW REQUIRED IMPORTED_TARGET glfw3)
	find_package(OpenGL REQUIRED)

	# Dear ImGui core + GLFW/OpenGL3 backends, built as their own target so the
	# project's strict warning flags don't apply to vendored ImGui sources.
	add_library(imgui STATIC
		third_party/imgui/imgui.cpp
		third_party/imgui/imgui_draw.cpp
		third_party/imgui/imgui_tables.cpp
		third_party/imgui/imgui_widgets.cpp
		third_party/imgui/backends/imgui_impl_glfw.cpp
		third_party/imgui/backends/imgui_impl_opengl3.cpp
	)
	target_include_directories(imgui PUBLIC
		third_party/imgui
		third_party/imgui/backends
	)
	target_link_libraries(imgui PUBLIC PkgConfig::GLFW OpenGL::GL)
	# ImVec2/ImVec4 arithmetic operators, for the custom controls
	target_compile_definitions(imgui PUBLIC IMGUI_DEFINE_MATH_OPERATORS)

	# JetBrains Mono is compiled into the binary so the GUI needs no font files at runtime.
	set(WIFISCAN_FONT_DIR ${CMAKE_SOURCE_DIR}/third_party/fonts/JetBrainsMono)
	set(WIFISCAN_EMBEDDED_FONTS_CPP ${CMAKE_BINARY_DIR}/generated/EmbeddedFonts.cpp)
	add_custom_command(
		OUTPUT ${WIFISCAN_EMBEDDED_FONTS_CPP}
		COMMAND ${CMAKE_COMMAND} -DFONT_DIR=${WIFISCAN_FONT_DIR} -DOUTPUT=${WIFISCAN_EMBEDDED_FONTS_CPP}
			-P ${CMAKE_SOURCE_DIR}/cmake/EmbedFonts.cmake
		DEPENDS
			${WIFISCAN_FONT_DIR}/JetBrainsMono-Regular.ttf
			${WIFISCAN_FONT_DIR}/JetBrainsMono-SemiBold.ttf
			${WIFISCAN_FONT_DIR}/JetBrainsMono-Italic.ttf
			${CMAKE_SOURCE_DIR}/cmake/EmbedFonts.cmake
		COMMENT "Embedding JetBrains Mono fonts"
		VERBATIM
	)

	target_sources(wifiscan PRIVATE
		src/gui/Theme.cpp
		src/gui/Fonts.cpp
		${WIFISCAN_EMBEDDED_FONTS_CPP}
		src/gui/ImGuiExtras.cpp
		src/gui/controls/Bevel.cpp
		src/gui/controls/KeyGroup.cpp
		src/gui/controls/SegmentedControl.cpp
		src/gui/controls/PushButton.cpp
		src/gui/controls/Checkbox.cpp
		src/gui/controls/StopSlider.cpp
		src/gui/controls/ComboBox.cpp
		src/gui/controls/Popover.cpp
		src/gui/controls/EtchedPanel.cpp
		src/gui/StatusBarPanel.cpp
		src/gui/NetworkTablePanel.cpp
		src/gui/BandAxis.cpp
		src/gui/ChannelAxis.cpp
		src/gui/FrequencyAxis.cpp
		src/gui/ApLabel.cpp
		src/gui/SpectrumView.cpp
		src/gui/LanesView.cpp
		src/gui/SpectrumPanel.cpp
		src/gui/App.cpp
	)
	target_link_libraries(wifiscan PRIVATE imgui)
	target_compile_definitions(wifiscan PRIVATE WIFISCAN_GUI)
endif()

if(WIFISCAN_ENABLE_RF)
	pkg_check_modules(HACKRF REQUIRED IMPORTED_TARGET libhackrf)

	target_sources(wifiscan PRIVATE
		src/rf/Fft.cpp
		src/rf/SweepAssembler.cpp
		src/rf/PersistenceHistogram.cpp
		src/rf/HackRfSpectrumScanner.cpp
		src/rf/SweepSession.cpp
		src/gui/Colormap.cpp
		src/gui/PersistenceTexture.cpp
		src/gui/SpectrumRfView.cpp
		src/gui/RfControls.cpp
	)
	# PocketFFT is header-only; SYSTEM keeps the project's strict warnings off it.
	target_include_directories(wifiscan SYSTEM PRIVATE third_party/pocketfft)
	target_link_libraries(wifiscan PRIVATE PkgConfig::HACKRF)
	target_compile_definitions(wifiscan PRIVATE WIFISCAN_RF)
endif()

include(GNUInstallDirs)
install(TARGETS wifiscan RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
