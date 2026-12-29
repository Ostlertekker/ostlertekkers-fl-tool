cmake_minimum_required(VERSION 3.22)
# Windows: Laufzeit fest einbauen, dann braucht niemand extra Visual-C++-Pakete
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
# Version: genau diese Zeile setzt release.sh (GitHub baut daraus das Release v<Version>)
unset(APP_VERSION CACHE)
set(APP_VERSION "2.0.94")
project(OstlerTekkersFLTool VERSION ${APP_VERSION})

# JUCE: liegt im Ordner JUCE daneben, sonst wird es automatisch geladen
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
elseif(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                         GIT_TAG 8.0.18-security GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

include(cmake/JuceSicherheit.cmake)

juce_add_gui_app(OstlerTekkersFLTool
    PRODUCT_NAME "OstlerTekkers FL Tool"
    COMPANY_NAME "OstlerTekker"
    COMPANY_COPYRIGHT "Copyright 2026 OSTLERTEKKER"
    BUNDLE_ID "de.ostlertekker.fltool"
    DOCUMENT_EXTENSIONS otfl        # Doppelklick auf eine Setup-Datei oeffnet das FL Tool
    VERSION ${APP_VERSION}
    # macOS: Kategorie im Finder/Launchpad, Mindestversion, Retina, Dunkelmodus
    PLIST_TO_MERGE "<plist><dict>
        <key>LSApplicationCategoryType</key><string>public.app-category.music</string>
        <key>LSMinimumSystemVersion</key><string>11.0</string>
        <key>NSHighResolutionCapable</key><true/>
        <key>NSRequiresAquaSystemAppearance</key><false/>
        <key>NSAudioCaptureUsageDescription</key><string>Mini-Meter und NovaStage zeigen den Ton als Pegel und Spektrum an. Es wird nichts aufgenommen oder gespeichert.</string>
        <key>NSHumanReadableCopyright</key><string>Copyright 2026 OSTLERTEKKER</string>
    </dict></plist>"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon.png"
    MICROPHONE_PERMISSION_ENABLED TRUE   # macOS: Audio-Eingang fuer die audio-reaktiven nano-LEDs
    MICROPHONE_PERMISSION_TEXT "Audio-Eingang (z. B. BlackHole) fuer die audio-reaktiven LEDs deines nanoKONTROL2."
    NEEDS_WEBVIEW2 TRUE)            # Windows: Web-Ansicht fuer Videos/GIFs/Links (WebView2)

juce_add_binary_data(FLToolData SOURCES
    Resources/device_OstlerTekkers_NanoKonfig.py
    Resources/LIZENZ.txt
    Resources/ANLEITUNG.txt
    Resources/logo.png
    Resources/logo_4k.png
    Resources/logo_bwk_4k.png
    Resources/trayicon.png
    Resources/fltool.png
    Resources/nano_photo.png
    Resources/fonts/Inter-Regular.ttf
    Resources/fonts/Inter-SemiBold.ttf
    Resources/fonts/Inter-Bold.ttf
    Resources/korg/korg_esx1_sm.json
    Resources/korg/korg_esx1_sd.json
    Resources/korg/korg_emx1_sm.json
    Resources/korg/korg_emx1_sd.json
    Resources/korg/korg_electribe2.json
    Resources/korg/korg_electribe2_sampler.json
    Resources/korg/korg_firmware.json
    Resources/korg/photos/device_esx1.jpg
    Resources/korg/photos/device_emx1.jpg
    Resources/korg/photos/device_e2.jpg
    Resources/korg/photos/device_es2.jpg)

juce_generate_juce_header(OstlerTekkersFLTool)
target_sources(OstlerTekkersFLTool PRIVATE Source/Main.cpp)
# KICK PRO (privat, Premium-Feature): nur wenn der Ordner KickPro/ da ist. Die CI holt ihn mit dem
# Secret KICKPRO_TOKEN aus dem privaten Repo. Ohne den Ordner baut das FL Tool ganz normal.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/KickPro/KickPro.cmake")
    include(KickPro/KickPro.cmake)
    kickpro_add(OstlerTekkersFLTool)
    message(STATUS "KICK PRO wird eingebaut")
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/KickPro/NovaStage/NovaStage.cmake")
        include(KickPro/NovaStage/NovaStage.cmake)      # NovaStage-Skripte (privat)
        novastage_add(OstlerTekkersFLTool)
    endif()
endif()
if(APPLE)
    target_sources(OstlerTekkersFLTool PRIVATE Source/Platform_mac.mm)
elseif(WIN32)
    target_sources(OstlerTekkersFLTool PRIVATE Source/Platform_win.cpp)
    target_compile_options(OstlerTekkersFLTool PRIVATE /utf-8)
else()
    target_sources(OstlerTekkersFLTool PRIVATE Source/Platform_linux.cpp)
    target_link_libraries(OstlerTekkersFLTool PRIVATE juce::pkgconfig_JUCE_BROWSER_LINUX_DEPS)   # nur Linux-Testbuild
    if(OTFL_LINUX_TEST)
        target_compile_definitions(OstlerTekkersFLTool PRIVATE OTFL_TEST_HOOKS=1)      # nur im Linux-Testbuild, nie in Mac/Windows
        target_link_libraries(OstlerTekkersFLTool PRIVATE curl)
    endif()
endif()

target_compile_definitions(OstlerTekkersFLTool PRIVATE
    JUCE_WEB_BROWSER=1
    JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
    JUCE_USE_CURL=$<IF:$<AND:$<PLATFORM_ID:Linux>,$<BOOL:${OTFL_LINUX_TEST}>>,1,0>
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:OstlerTekkersFLTool,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:OstlerTekkersFLTool,JUCE_VERSION>")

target_link_libraries(OstlerTekkersFLTool PRIVATE
    FLToolData
    juce::juce_gui_basics
    juce::juce_gui_extra
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_cryptography
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------- Automatische Tests (Linux/CI)
option(OTFL_BUILD_TESTS "Testprogramm bauen" OFF)
if(OTFL_BUILD_TESTS)
    juce_add_console_app(OstlerTekkersFLToolTests PRODUCT_NAME "OstlerTekkersFLToolTests" VERSION ${APP_VERSION})
    juce_generate_juce_header(OstlerTekkersFLToolTests)
    target_sources(OstlerTekkersFLToolTests PRIVATE tests/cpp/Tests.cpp)
    if(APPLE)
        target_sources(OstlerTekkersFLToolTests PRIVATE Source/Platform_mac.mm)
    elseif(WIN32)
        target_sources(OstlerTekkersFLToolTests PRIVATE Source/Platform_win.cpp)
        target_compile_options(OstlerTekkersFLToolTests PRIVATE /utf-8)
    else()
        target_sources(OstlerTekkersFLToolTests PRIVATE Source/Platform_linux.cpp)
        target_link_libraries(OstlerTekkersFLToolTests PRIVATE juce::pkgconfig_JUCE_BROWSER_LINUX_DEPS curl)
    endif()
    target_compile_definitions(OstlerTekkersFLToolTests PRIVATE
        JUCE_WEB_BROWSER=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_USE_CURL=$<IF:$<PLATFORM_ID:Linux>,1,0> JUCE_USE_MP3AUDIOFORMAT=1 JUCE_UNIT_TESTS=1 OTFL_TEST_HOOKS=1
        JUCE_APPLICATION_NAME_STRING="OstlerTekkers FL Tool"
        JUCE_APPLICATION_VERSION_STRING="${APP_VERSION}")
    target_link_libraries(OstlerTekkersFLToolTests PRIVATE
        FLToolData juce::juce_gui_basics juce::juce_gui_extra juce::juce_audio_utils
        juce::juce_audio_formats juce::juce_cryptography juce::juce_dsp juce::juce_recommended_config_flags)
endif()
