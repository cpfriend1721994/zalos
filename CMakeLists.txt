cmake_minimum_required(VERSION 3.22)
project(zalos VERSION 1.4.1 LANGUAGES CXX)
option(BUILD_TESTING "Build unit tests" ON)
set(ZALOS_SANITIZE "" CACHE STRING "Sanitizers for every target (for example address;undefined or thread)")
option(ZALOS_COVERAGE "Instrument every target for gcov coverage" OFF)
if(ZALOS_SANITIZE)
    string(REPLACE ";" "," ZALOS_SANITIZE_FLAG "${ZALOS_SANITIZE}")
    add_compile_options(-fsanitize=${ZALOS_SANITIZE_FLAG} -fno-omit-frame-pointer -g)
    add_link_options(-fsanitize=${ZALOS_SANITIZE_FLAG})
endif()
if(ZALOS_COVERAGE)
    add_compile_options(--coverage -O0 -g)
    add_link_options(--coverage)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-ffunction-sections -fdata-sections -fstack-protector-strong)
    if(CMAKE_BUILD_TYPE MATCHES "^(Release|RelWithDebInfo)$")
        add_compile_options(-U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=2)
    endif()
    add_link_options(-Wl,--gc-sections)
    find_program(ZALOS_MOLD_LINKER mold)
    if(ZALOS_MOLD_LINKER)
        include(CheckLinkerFlag)
        check_linker_flag(CXX "-fuse-ld=mold" zalos_mold_ok)
        if(zalos_mold_ok)
            add_link_options(-fuse-ld=mold)
        endif()
    endif()
endif()

if(NOT "$ENV{ZALOS_EMULATED}" STREQUAL "1"
   AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$"
   AND CMAKE_BUILD_TYPE MATCHES "^(Release|RelWithDebInfo)$")
    include(CheckIPOSupported)
    check_ipo_supported(RESULT zalos_ipo_ok)
    if(zalos_ipo_ok)
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)
    endif()
endif()

find_package(Qt6 6.8 REQUIRED COMPONENTS
    Core
    Gui
    Qml
    Quick
    QuickControls2
    Network
    DBus
    Svg
    Sql
    WebSockets
    Multimedia
)
qt_standard_project_setup()

find_package(OpenSSL REQUIRED)
find_package(ZLIB REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LZMA REQUIRED liblzma)
pkg_check_modules(ZSTD REQUIRED IMPORTED_TARGET libzstd)

include(CheckIncludeFileCXX)
check_include_file_cxx(wels/codec_api.h ZALOS_HAVE_OPENH264)
if(ZALOS_HAVE_OPENH264)
    add_compile_definitions(ZALOS_HAVE_OPENH264)
else()
    message(WARNING "OpenH264 headers (wels/codec_api.h) not found: call video will be unavailable")
endif()

include(GNUInstallDirs)

set(ZALOS_COMMON_SOURCES
    src/core/crypto/db_cross.h
    src/core/crypto/db_cross.cpp
    src/core/fs/file_utils.h
    src/core/fs/file_utils.cpp
    src/core/media/media_utils.h
    src/core/media/media_utils.cpp
    src/core/call/zcall_engine.h
    src/core/call/zcall_engine.cpp
    src/core/call/camera_sender.h
    src/core/call/camera_sender.cpp
    src/core/call/h264_codec.h
    src/core/call/h264_codec.cpp
    src/core/call/peer_video.h
    src/core/call/peer_video.cpp
    src/core/call/portal_screen_cast.h
    src/core/call/portal_screen_cast.cpp
    src/core/platform/single_instance.h
    src/core/platform/single_instance.cpp
    src/core/network/message_scheduler.h
    src/core/network/message_scheduler.cpp
    src/core/media/voice_recorder.h
    src/core/media/voice_recorder.cpp
    src/core/platform/shortcut_map.h
    src/core/platform/shortcut_map.cpp
    src/core/platform/wheel_boost.h
    src/core/platform/wheel_boost.cpp
    src/core/platform/swipe_back.h
    src/core/platform/swipe_back.cpp
    src/core/platform/wheel_zoom.h
    src/core/platform/wheel_zoom.cpp
    src/core/platform/middle_autoscroll.h
    src/core/platform/middle_autoscroll.cpp
    src/core/platform/app_lock.h
    src/core/platform/app_lock.cpp
    src/core/platform/background_portal.h
    src/core/platform/background_portal.cpp
    src/core/platform/print_portal.h
    src/core/platform/print_portal.cpp
    src/core/platform/media_controls.h
    src/core/platform/media_controls.cpp
    src/core/platform/storage_manager.h
    src/core/platform/storage_manager.cpp
    src/core/platform/app_settings.h
    src/core/platform/app_settings.cpp
    src/core/platform/window_frame.h
    src/core/platform/window_frame.cpp
    src/core/network/error_catalog.h
    src/core/network/error_catalog.cpp
    src/core/network/url_policy.h
    src/core/network/url_policy.cpp
    src/core/network/deep_link.h
    src/core/network/deep_link.cpp
    src/core/models/message_search_model.h
    src/core/models/message_search_model.cpp
    src/core/models/emoji_catalog.h
    src/core/models/emoji_catalog.cpp
    src/core/models/rich_composer.h
    src/core/models/rich_composer.cpp
    src/core/sync/v2/sync_v2_crypto.cpp
    src/core/sync/v2/sync_v2_frames.cpp
    src/core/network/zalo_crypto.h
    src/core/network/zalo_crypto.cpp
    src/core/network/qrcodegen.hpp
    src/core/network/qrcodegen.cpp
    src/core/models/list_diff.h
    src/core/models/conversation_model.h
    src/core/models/conversation_model.cpp
    src/core/models/message_model.h
    src/core/models/message_model.cpp
    src/core/models/contact_model.h
    src/core/models/contact_model.cpp
    src/core/platform/browser_session_reader.h
    src/core/platform/browser_session_reader.cpp
    src/core/platform/system_tray.h
    src/core/platform/system_tray.cpp
    src/core/platform/sound_engine.h
    src/core/platform/sound_engine.cpp
    src/core/platform/render_profile.cpp
    src/core/platform/vulkan_probe.h
    src/core/platform/vulkan_probe.cpp
    src/core/platform/multimedia_support.cpp
    src/core/platform/app_updater.cpp
    src/core/platform/avatar_image_provider.h
    src/core/platform/avatar_image_provider.cpp
    src/core/offline/pc_backup.h
    src/core/offline/pc_backup.cpp
)

add_library(zalos_core_common STATIC ${ZALOS_COMMON_SOURCES})
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(zalos_core_common PRIVATE $<$<CONFIG:Release>:-Os>)
endif()
target_include_directories(zalos_core_common PUBLIC
    src/core/models src/core/call src/core/offline src/core/network src/core/platform src/core/media
    src
    src/core
    ${LZMA_INCLUDE_DIRS}
)
target_compile_definitions(zalos_core_common PRIVATE ZALOS_APP_VERSION="${PROJECT_VERSION}")
target_precompile_headers(zalos_core_common PRIVATE src/core/pch.h)
qt_extract_metatypes(zalos_core_common)
target_link_libraries(zalos_core_common PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Network
    Qt6::DBus
    Qt6::Svg
    Qt6::Sql
    Qt6::WebSockets
    Qt6::Multimedia
    OpenSSL::Crypto
    ZLIB::ZLIB
    ${LZMA_LIBRARIES}
    PkgConfig::ZSTD
    ${CMAKE_DL_LIBS}
)

set(ZALOS_APP_SOURCES
    src/core/call/call_bridge.h
    src/core/call/call_bridge.cpp
    src/core/platform/desktop_notifications.h
    src/core/platform/desktop_notifications.cpp
    src/core/media/software_video_item.h
    src/core/media/software_video_item.cpp
    src/core/network/group_admin.h
    src/core/network/group_admin.cpp
    src/core/network/label_manager.h
    src/core/network/label_manager.cpp
    src/core/network/business_tools.h
    src/core/network/business_tools.cpp
    src/core/platform/ui_state.h
    src/core/platform/ui_state.cpp
    src/core/network/sticker_store.h
    src/core/network/sticker_store.cpp
    src/core/network/pin_board.h
    src/core/network/pin_board.cpp
    src/core/sync/mobile_history_sync.cpp
    src/core/offline/offline_store.h
    src/core/offline/offline_store.cpp
    src/core/offline/media_archive.h
    src/core/offline/media_archive.cpp
    src/core/offline/data_transfer.h
    src/core/offline/data_transfer.cpp
    src/core/offline/pc_backup_store.cpp
    src/core/network/zalo_api_client.h
    src/core/network/zalo_api_client.cpp
    src/core/network/zalo_session.h
    src/core/network/zalo_session.cpp
    src/core/network/zalo_session_api.cpp
    src/core/network/zalo_session_realtime.cpp
    src/core/network/zalo_client.h
    src/core/network/zalo_client.cpp
    src/core/network/zalo_client_messages.cpp
    src/core/network/zalo_client_profile.cpp
    src/core/network/zalo_client_social.cpp
    src/core/network/zalo_client_polls.cpp
    src/core/platform/theme_manager.h
    src/core/platform/theme_manager.cpp
    src/core/platform/icon_image_provider.h
    src/core/platform/icon_image_provider.cpp
    src/core/platform/dependency_report.cpp
    src/core/platform/file_picker.h
    src/core/platform/file_picker.cpp
    src/core/platform/qml_singletons.h
)

qt_add_library(zalos_app STATIC ${ZALOS_APP_SOURCES})
set_target_properties(zalos_app PROPERTIES INTERPROCEDURAL_OPTIMIZATION OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(zalos_app PRIVATE $<$<CONFIG:Release>:-Os>)
endif()

set_source_files_properties(src/qml/Theme.qml src/qml/I18n.qml src/qml/ImageViewerState.qml src/qml/UiWindow.qml
    PROPERTIES
        QT_QML_SINGLETON_TYPE TRUE
)

set(ZALOS_QML_MODULE_OPTIONS)
if(NOT BUILD_TESTING AND Qt6_VERSION VERSION_GREATER_EQUAL 6.10)
    list(APPEND ZALOS_QML_MODULE_OPTIONS DISCARD_QML_CONTENTS)
endif()

qt_add_qml_module(zalos_app
    URI Zalos
    VERSION 1.0
    CLASS_NAME ZalosPlugin
    DEPENDENCIES QtQuick
    ${ZALOS_QML_MODULE_OPTIONS}
    QML_FILES
        src/qml/Main.qml
        src/qml/NavigationRail.qml
        src/qml/Sidebar.qml
        src/qml/WelcomeArea.qml
        src/qml/ChatArea.qml
        src/qml/ChatComposerToolbar.qml
        src/qml/ChatHeaderBar.qml
        src/qml/ChatPinOverlay.qml
        src/qml/ChatSearchBar.qml
        src/qml/ChatMessageRow.qml
        src/qml/ChatQuickMessagePopup.qml
        src/qml/ChatReminderPopup.qml
        src/qml/ChatMessageMenu.qml
        src/qml/ChatContactCard.qml
        src/qml/ChatLinkCard.qml
        src/qml/ChatBankCard.qml
        src/qml/ChatLocationCard.qml
        src/qml/ChatVoiceCard.qml
        src/qml/ChatCallCard.qml
        src/qml/Theme.qml
        src/qml/UiWindow.qml
        src/qml/LoginView.qml
        src/qml/SettingsModal.qml
        src/qml/SettingsStorageTab.qml
        src/qml/SettingsSyncTab.qml
        src/qml/SettingsAboutTab.qml
        src/qml/SettingsGeneralTab.qml
        src/qml/SettingsLanguageTab.qml
        src/qml/SettingsAppearanceTab.qml
        src/qml/SettingsChatTab.qml
        src/qml/SettingsNotificationsTab.qml
        src/qml/SettingsPrivacyTab.qml
        src/qml/SettingsSecurityTab.qml
        src/qml/SettingsSectionTitle.qml
        src/qml/SettingsSectionHint.qml
        src/qml/SettingsRow.qml
        src/qml/SettingsToggleRow.qml
        src/qml/SettingsSegmentedOption.qml
        src/qml/SettingsPreviewOption.qml
        src/qml/SettingsSoundPicker.qml
        src/qml/UserProfileModal.qml
        src/qml/ZConfirmDialog.qml
        src/qml/AddFriendModal.qml
        src/qml/CreateGroupModal.qml
        src/qml/ConversationInfoPanel.qml
        src/qml/EmojiPickerPopup.qml
        src/qml/ContactsView.qml
        src/qml/ZIcon.qml
        src/qml/ZAvatar.qml
        src/qml/CallOverlay.qml
        src/qml/ZMaskEffect.qml
        src/qml/ZBlurEffect.qml
        src/qml/ChatJumpDownButton.qml
        src/qml/ChatReactionJumpButton.qml
        src/qml/ChatUnreadBar.qml
        src/qml/ChatPollBlock.qml
        src/qml/LockScreen.qml
        src/qml/ZButton.qml
        src/qml/ZIconButton.qml
        src/qml/SearchHitRow.qml
        src/qml/ZModalScrim.qml
        src/qml/ZEmptyState.qml
        src/qml/ShortcutsDialog.qml
        src/qml/ZTextField.qml
        src/qml/ZEditMenu.qml
        src/qml/ZComboBox.qml
        src/qml/SyncPromptDialog.qml
        src/qml/ForwardMessageModal.qml
        src/qml/CreatePollModal.qml
        src/qml/PollVoteDialog.qml
        src/qml/ZVideoView.qml
        src/qml/GroupManageModal.qml
        src/qml/GroupJoinModal.qml
        src/qml/LabelManageModal.qml
        src/qml/UpdateBanner.qml
        src/qml/WindowTitleBar.qml
        src/qml/WindowResizeFrame.qml
        src/qml/I18n.qml
        src/qml/ZMenuRow.qml
        src/qml/ZMenuDivider.qml
        src/qml/ZMenuHeader.qml
        src/qml/ZPopupMenu.qml
        src/qml/ImageViewer.qml
        src/qml/ImageViewerState.qml
        src/qml/ZSwitch.qml
        src/qml/ZCheckBox.qml
        src/qml/ZRadio.qml
        src/qml/ZRoundedImage.qml
        src/qml/MediaSource.js
        src/qml/ZSticker.qml
        src/qml/PopupHost.qml
        src/qml/PinDetailHost.qml
        src/qml/AppLinkPopup.qml
        src/qml/HiddenPinPopup.qml
        src/qml/PinMenuHost.qml
        src/qml/PinTopicRow.qml
        src/qml/PinMoreButton.qml
        src/qml/CloudView.qml
        src/qml/KikiView.qml
        src/qml/BusinessToolsModal.qml
    RESOURCES
        assets/icons/zalos.svg
        assets/icons/pacman.svg
)

target_include_directories(zalos_app PUBLIC
    src/core/models src/core/call src/core/offline src/core/network src/core/platform src/core/media
    src
    src/core
    ${LZMA_INCLUDE_DIRS}
)
target_compile_definitions(zalos_app PUBLIC ZALOS_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    ZALOS_APP_VERSION="${PROJECT_VERSION}")
if(BUILD_TESTING)
    target_compile_definitions(zalos_app PUBLIC ZALOS_CALL_BUILD_PATH="$<TARGET_FILE:zalos-call>")
endif()
target_precompile_headers(zalos_app PRIVATE src/core/pch.h)

option(ZALOS_QML_AOT "Compile QML bindings to C++ (ties the binary to the build's Qt minor version)" ON)
if(ZALOS_QML_AOT)
    set_property(TARGET zalos_app PROPERTY QT_QMLCACHEGEN_ARGUMENTS)
else()
    set_target_properties(zalos_app PROPERTIES QT_QMLCACHEGEN_ARGUMENTS "--only-bytecode")
endif()

target_link_libraries(zalos_app PUBLIC
    zalos_core_common
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Network
    Qt6::DBus
    Qt6::Svg
    Qt6::Sql
    Qt6::WebSockets
    Qt6::Multimedia
    OpenSSL::Crypto
    ZLIB::ZLIB
    ${LZMA_LIBRARIES}
    PkgConfig::ZSTD
    ${CMAKE_DL_LIBS}
)

qt_add_executable(zalos src/main.cpp)
set_target_properties(zalos PROPERTIES INTERPROCEDURAL_OPTIMIZATION OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(zalos PRIVATE $<$<CONFIG:Release>:-Os>)
endif()
target_link_libraries(zalos PRIVATE zalos_app zalos_appplugin)

if(UNIX AND NOT APPLE)
    target_link_options(zalos PRIVATE -Wl,--as-needed -Wl,-z,relro,-z,now)
endif()

install(TARGETS zalos
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

set(ZCALL_BUILD_TESTS ${BUILD_TESTING} CACHE BOOL "" FORCE)
add_subdirectory(engines/zcall-cpp)
add_custom_target(zalos_call_audio_beside_engine ALL
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:zalos-call-audio> $<TARGET_FILE_DIR:zalos-call>
    DEPENDS zalos-call zalos-call-audio
    VERBATIM)

install(FILES assets/zalos.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)

install(FILES assets/metainfo/io.github.cpfriend1721994.zalos.metainfo.xml
    DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo
)

install(FILES assets/icons/zalos.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
)

install(FILES assets/fonts/ZalosEmoji-CBDT.ttf assets/fonts/NotoSans-VF.ttf assets/fonts/NotoSans-OFL.txt
    DESTINATION ${CMAKE_INSTALL_DATADIR}/zalos/fonts
)

if(BUILD_TESTING)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)

    add_executable(test_pc_backup tests/test_pc_backup.cpp)
    target_include_directories(test_pc_backup PRIVATE src src/core)
    target_link_libraries(test_pc_backup PRIVATE zalos_core_common Qt6::Core Qt6::Test OpenSSL::Crypto)
    add_test(NAME test_pc_backup COMMAND test_pc_backup)
    
    add_executable(test_crypto
        tests/test_crypto.cpp
    )
    target_include_directories(test_crypto PRIVATE src src/core ${LZMA_INCLUDE_DIRS})
    target_link_libraries(test_crypto PRIVATE
        zalos_core_common
        Qt6::Core
        Qt6::Test
        OpenSSL::Crypto
        ${LZMA_LIBRARIES}
        PkgConfig::ZSTD
        ${CMAKE_DL_LIBS}
    )
    add_test(NAME test_crypto COMMAND test_crypto)

    add_executable(test_models
        tests/test_models.cpp
    )
    target_include_directories(test_models PRIVATE src src/core)
    target_link_libraries(test_models PRIVATE
        zalos_core_common
        Qt6::Core
        Qt6::Qml
        Qt6::Test
    )
    add_test(NAME test_models COMMAND test_models)

    add_executable(test_protocol
        tests/test_protocol.cpp
    )
    target_include_directories(test_protocol PRIVATE src src/core)
    target_link_libraries(test_protocol PRIVATE
        zalos_core_common
        Qt6::Core
        Qt6::Test
        OpenSSL::Crypto
        ZLIB::ZLIB
    )
    add_test(NAME test_protocol COMMAND test_protocol)

    add_executable(test_errors
        tests/test_errors.cpp
    )
    target_include_directories(test_errors PRIVATE src src/core)
    target_link_libraries(test_errors PRIVATE
        zalos_core_common
        Qt6::Core
        Qt6::Test
    )
    add_test(NAME test_errors COMMAND test_errors)

    add_executable(test_sync_v2
        tests/test_sync_v2.cpp
    )
    target_compile_definitions(test_sync_v2 PRIVATE ZALOS_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    target_include_directories(test_sync_v2 PRIVATE src src/core)
    target_link_libraries(test_sync_v2 PRIVATE
        zalos_core_common
        Qt6::Core
        Qt6::Test
        OpenSSL::Crypto
        PkgConfig::ZSTD
    )
    add_test(NAME test_sync_v2 COMMAND test_sync_v2)

    add_library(zalos_test_pch OBJECT tests/test_pch.cpp)
    target_compile_definitions(zalos_test_pch PUBLIC ZALOS_BUILD_DIR="${CMAKE_CURRENT_BINARY_DIR}")
    target_include_directories(zalos_test_pch PUBLIC .)
    target_link_libraries(zalos_test_pch PUBLIC zalos_app Qt6::Test)
    target_precompile_headers(zalos_test_pch PRIVATE src/core/pch.h)

    foreach(zalos_test IN ITEMS test_pc_transfer test_e2e test_qr_login test_mpris_bus test_fuzz)
        add_executable(${zalos_test} tests/${zalos_test}.cpp)
        target_link_libraries(${zalos_test} PRIVATE zalos_test_pch)
        target_precompile_headers(${zalos_test} REUSE_FROM zalos_test_pch)
    endforeach()
    add_test(NAME test_pc_transfer COMMAND test_pc_transfer)
    add_test(NAME test_e2e COMMAND test_e2e)
    add_test(NAME test_qr_login COMMAND test_qr_login)
    add_test(NAME test_mpris_bus COMMAND dbus-run-session -- $<TARGET_FILE:test_mpris_bus>)
    add_test(NAME test_fuzz COMMAND test_fuzz)

    add_executable(test_system
        tests/test_system.cpp
        tests/test_system_ui.cpp
        tests/test_system_chat.cpp
        tests/test_system_social.cpp
        tests/test_system_data.cpp
        tests/test_system_call.cpp
        tests/test_system_platform.cpp
    )
    add_dependencies(test_system zalos)
    target_precompile_headers(test_system REUSE_FROM zalos_test_pch)
    target_link_libraries(test_system PRIVATE zalos_test_pch zalos_appplugin)
    add_test(NAME test_system_ui COMMAND test_system --suite=ui)
    add_test(NAME test_system_chat COMMAND test_system --suite=chat)
    add_test(NAME test_system_social COMMAND test_system --suite=social)
    add_test(NAME test_system_data COMMAND test_system --suite=data)
    add_test(NAME test_system_call COMMAND test_system --suite=call)
    add_test(NAME test_system_platform COMMAND test_system --suite=platform)
    add_executable(test_qml_gates "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_qml_gates.cpp")
    set_target_properties(test_qml_gates PROPERTIES AUTOMOC ON)
    target_link_libraries(test_qml_gates PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
    target_compile_definitions(test_qml_gates PRIVATE
        ZALOS_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
        ZALOS_BUILD_DIR="${CMAKE_CURRENT_BINARY_DIR}"
        ZALOS_AOT_MIN=93
        ZALOS_AOT_GATE=1)
    add_dependencies(test_qml_gates zalos)
    add_test(NAME qml_style_lint COMMAND test_qml_gates qmlStyle)
    add_test(NAME qml_aot_coverage COMMAND test_qml_gates qmlAotCoverage)
    add_test(NAME cpp_invariants COMMAND test_qml_gates cppInvariants)
    add_test(NAME text_invariants COMMAND test_qml_gates textInvariants)
    find_program(ZALOS_CPPCHECK cppcheck)
    if(ZALOS_CPPCHECK)
        add_test(NAME cppcheck_core COMMAND ${ZALOS_CPPCHECK} --std=c++20 --library=qt --library=posix
            --enable=warning,portability --inline-suppr --suppress=missingIncludeSystem --suppress=unmatchedSuppression
            --suppressions-list=${CMAKE_CURRENT_SOURCE_DIR}/tests/cppcheck.suppressions
            --error-exitcode=1 --max-configs=1 -I ${CMAKE_CURRENT_SOURCE_DIR}/src -I ${CMAKE_CURRENT_SOURCE_DIR}/src/core
            "-DZALOS_SOURCE_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}\"" "-DZALOS_APP_VERSION=\"${PROJECT_VERSION}\"" "-DZALOS_CALL_BUILD_PATH=\"zalos-call\""
            ${CMAKE_CURRENT_SOURCE_DIR}/src/core)
    endif()
    add_test(NAME ui_visual_diff COMMAND test_qml_gates uiVisualDiff)

    add_test(NAME cli_accepts_force_sync_v2 COMMAND zalos --force-sync-v2 --version)
    set_tests_properties(cli_accepts_force_sync_v2 PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

