MESSAGE(STATUS "CMakeLinux included!")

#SET(CMAKE_BUILD_TYPE Static)
#SET(CMAKE_BUILD_TYPE Release)
#SET(CMAKE_BUILD_TYPE Debug)

#add definitions, compiler switches, etc.
#ADD_DEFINITIONS(-Wall -g -c -save-temps)
# ADD_DEFINITIONS(-Wall -O2 -g -static)
#-pg for profile information 
#ADD_DEFINITIONS(-Wall -O2 -pg -static)
#ADD_DEFINITIONS(-Wall -O2 -pg )

#need to link to some other libraries ? just add them here
#TARGET_LINK_LIBRARIES(libxml++-2.6)
#SET_TARGET_PROPERTIES(PROPERTIES LINK_FLAGS "-pg")
#SET_TARGET_PROPERTIES(PROPERTIES STATIC_LIBRARY_FLAGS "1")

#TARGET_LINK_LIBRARIES(${TARGET_NAME} -L/usr/lib/ -lrt -lm -lc -lstdc++ -lgcc --static )
#TARGET_LINK_LIBRARIES(${TARGET_NAME} -L/usr/lib/ -lrt -lm -lc -pg -lstdc++ -lgcc --static )
#TARGET_LINK_LIBRARIES(${TARGET_NAME} -L/usr/lib/ -lrt -lm -lc -lstdc++ -lgcc )

SET ( HT_DIR "/usr/include/httrack/" )
IF(EXISTS "${HT_DIR}" AND IS_DIRECTORY "${HT_DIR}")
    SET ( HTTRACK_INCLUDES_DIR "${HT_DIR}" )
    INCLUDE_DIRECTORIES(${HTTRACK_INCLUDES_DIR})
ELSE()
    SET ( HT_DIR "/usr/local/include/httrack/" )
    IF(EXISTS "${HT_DIR}" AND IS_DIRECTORY "${HT_DIR}")
	SET ( HTTRACK_INCLUDES_DIR "${HT_DIR}" )
	INCLUDE_DIRECTORIES(${HTTRACK_INCLUDES_DIR})
    ENDIF()
ENDIF()


IF( NOT HTTRACK_INCLUDES_DIR )
    MESSAGE(FATAL_ERROR "Please INSTALL the httrack, httrack-dev packages and try again")
#         RETURN()
ENDIF()

MESSAGE("httrack header directory found: " ${HTTRACK_INCLUDES_DIR})

FIND_LIBRARY(
    HTTRACK_LIBRARY NAMES httrack libhttrack.lib
    PATHS /usr/local/lib /usr/lib
    HINTS ${httrack_dirs1} ${httrack_dirs2} ${STAGING_LIBS_DIR}
    DOC "Path to httrack library."
)
IF(NOT HTTRACK_LIBRARY)
    MESSAGE(
	FATAL_ERROR
	"Could not find httrack library.\n"
	"You may need to INSTALL a package named libhttrack-dev or similarly."
    )
ENDIF()

EXEC_PROGRAM(cat ARGS /proc/cpuinfo | grep 'model name' | sed -e 's/.*: //' | wc -l
	    OUTPUT_VARIABLE CPU_NUMBER)
SET(CPU_NUMBER "${CPU_NUMBER}")

MESSAGE("Detected CPU number = " ${CPU_NUMBER})


option(WITH_DEBIAN OFF)
if(WITH_DEBIAN)
  add_subdirectory(debian)
endif(WITH_DEBIAN)



