# Adapted from the CardputerZero Template (MIT).
# SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
# SPDX-FileCopyrightText: 2026 Greg Weir
# SPDX-License-Identifier: MIT

include(GNUInstallDirs)
set(APP_DISPLAY_NAME "HamExamUSZero")
set(APP_PACKAGE_DESCRIPTION "Offline US amateur radio exam practice for Cardputer Zero")
set(APP_MAINTAINER "Greg Weir VA1GW <gweir@tartanleaf.com>")
configure_file(cmake/templates/app.desktop.in generated/package/hamexamuszero.desktop @ONLY)

install(TARGETS hamexamuszero RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/generated/package/hamexamuszero.desktop"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/APPLaunch/applications")
install(FILES packaging/hamexamuszero.png DESTINATION "${CMAKE_INSTALL_DATADIR}/APPLaunch/share/images")
install(FILES README.md LICENSE data/SOURCES.md data/Apache-2.0.txt assets/fonts/DejaVu-LICENSE.txt
    DESTINATION "${CMAKE_INSTALL_DOCDIR}")
install(FILES "${lvgl_SOURCE_DIR}/LICENCE.txt" DESTINATION "${CMAKE_INSTALL_DOCDIR}" RENAME LVGL-LICENSE.txt)
install(FILES "${nlohmann_json_SOURCE_DIR}/LICENSE.MIT" DESTINATION "${CMAKE_INSTALL_DOCDIR}"
    RENAME nlohmann-json-LICENSE.txt)

set(CPACK_GENERATOR DEB)
set(CPACK_PACKAGING_INSTALL_PREFIX /usr)
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_PACKAGE_NAME "${PROJECT_NAME}")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${APP_PACKAGE_DESCRIPTION}")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "${APP_MAINTAINER}")
set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/gregweir/HamExamUSZero")
set(CPACK_DEBIAN_PACKAGE_RELEASE "${APP_PACKAGE_REVISION}")
set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE arm64)
set(CPACK_DEBIAN_PACKAGE_SECTION education)
set(CPACK_DEBIAN_PACKAGE_DEPENDS "libc6 (>= 2.38), libstdc++6 (>= 13.2), libgcc-s1")
set(CPACK_STRIP_FILES TRUE)
set(CPACK_INSTALL_DEFAULT_DIRECTORY_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE
    GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
include(CPack)
