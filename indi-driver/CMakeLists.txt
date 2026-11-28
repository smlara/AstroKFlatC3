cmake_minimum_required(VERSION 3.18)
# La versión del driver INDI va aparte del firmware y de la app de Windows.
# De aquí salen la del driver (setVersion), la de indi_astrok_panel.xml y la
# del paquete .deb.
project(indi-astrok-panel VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

include(GNUInstallDirs)
find_package(PkgConfig REQUIRED)

# Las propiedades INDI::Property* y las interfaces LightBox/DustCap con
# capacidades son de INDI 2.
pkg_check_modules(INDI REQUIRED libindi>=2.0)
find_library(INDI_DRIVER_LIBRARY indidriver HINTS ${INDI_LIBRARY_DIRS} REQUIRED)

add_executable(indi_astrok_panel astrok_panel.cpp panel_serie.cpp)
target_include_directories(indi_astrok_panel PRIVATE ${INDI_INCLUDE_DIRS})
target_link_libraries(indi_astrok_panel ${INDI_DRIVER_LIBRARY})
target_compile_definitions(indi_astrok_panel PRIVATE
    ASTROK_VERSION_MAYOR=${PROJECT_VERSION_MAJOR}
    ASTROK_VERSION_MENOR=${PROJECT_VERSION_MINOR})

configure_file(indi_astrok_panel.xml.in ${CMAKE_CURRENT_BINARY_DIR}/indi_astrok_panel.xml @ONLY)

install(TARGETS indi_astrok_panel RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
# Donde INDI busca la lista de drivers (/usr/share/indi), para que los
# clientes lo ofrezcan.
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/indi_astrok_panel.xml DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/indi)

# ---- Paquete .deb (cpack -G DEB), el que se publica en bin/ ----
# Se compila en la máquina de destino (una Raspberry con PINS, arm64): las
# dependencias las saca dpkg-shlibdeps de las bibliotecas contra las que se ha
# enlazado, así que valen las versiones de esa distribución.
option(ASTROK_DEB_SHLIBDEPS "Compute .deb dependencies with dpkg-shlibdeps" ON)
set(CPACK_GENERATOR DEB)
set(CPACK_PACKAGE_NAME indi-astrok-panel)
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "INDI driver for the AstroK advanced flat panel (light box and servo dust cap, USB)")
set(CPACK_PACKAGE_CONTACT "Sergio Martinez")
set(CPACK_PACKAGING_INSTALL_PREFIX /usr)
set(CPACK_DEBIAN_PACKAGE_SECTION science)
set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://astrok.eu")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ${ASTROK_DEB_SHLIBDEPS})
# libindi1 no trae fichero shlibs (medido en PINS, INDI 2.2.3), así que
# dpkg-shlibdeps no la pone sola. Se suma a las que sí saca.
set(CPACK_DEBIAN_PACKAGE_DEPENDS "libindi1 (>= 2.0)")
# indi-astrok-panel_1.0.0_arm64.deb
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
include(CPack)
