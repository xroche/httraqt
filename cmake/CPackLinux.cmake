MESSAGE(STATUS "CPack for Linux configuration...")

SET(CMAKE_INSTALL_PREFIX "/usr")
# SET(CPACK_NATIVE_INSTALL_DIRECTORY "/usr/local/bin")
# SET(CPACK_INSTALL_DIRECTORY "/usr/bin")

INSTALL(TARGETS ${CMAKE_PROJECT_NAME} RUNTIME DESTINATION bin)
#INSTALL(TARGETS ${CMAKE_PROJECT_NAME} ${CMAKE_INSTALL_PREFIX}/bin)
#   INSTALL(TARGETS httraqt  ${INSTALL_TARGETS_DEFAULT_ARGS} )
INSTALL(DIRECTORY "icons" DESTINATION "/usr/share/" FILES_MATCHING PATTERN "*.*") 
INSTALL(DIRECTORY "lang" DESTINATION "/usr/share/httraqt/" FILES_MATCHING PATTERN "*.*") 
INSTALL(DIRECTORY "help" DESTINATION "/usr/share/httraqt/" FILES_MATCHING PATTERN "*.*") 

INSTALL(FILES ${desktop}
        DESTINATION "/usr/share/applications/"
        PERMISSIONS OWNER_READ GROUP_READ WORLD_READ)

# --- Package generation
set ( PACKAGE_NAME ${CMAKE_PROJECT_NAME} )
set ( PACKAGE_VERSION ${VERSION} )
set ( PACKAGE_RELEASE 0 )
set ( PACKAGE_MAINTAINER_NAME "Eduard Kalinowski" )
set ( PACKAGE_MAINTAINER_EMAIL "eduard_kalinowski@yahoo.de" )
set ( PACKAGE_DESCRIPTION "HTTraQt is the website copier for offline browsing" )
set ( PACKAGE_DESCRIPTION_SUMMARY "HTTraQt network tool" )
# set ( PACKAGE_DEPENDS ${hugr_dependencies} )


set ( PACKAGE_GROUP "Groupe" )
set ( PACKAGE_LICENSE "GPL3" )

INCLUDE(cmake/Rpmbuild.cmake)
if ( RPMBUILD_FOUND )
    add_rpm ( ${CMAKE_PROJECT_NAME} )
endif ( RPMBUILD_FOUND )

INCLUDE(cmake/DpkgDeb.cmake)
if ( DPKG_FOUND )
    add_debian_package ( ${CMAKE_PROJECT_NAME} )
endif ( DPKG_FOUND )

