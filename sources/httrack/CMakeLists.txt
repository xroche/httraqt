#CMakeLists.txt

set(MAIN_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/proxy/main.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/proxy/proxytrack.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/proxy/store.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/mmstrip/error.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/mmstrip/main.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/mmstrip/mms.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/minizip/ioapi.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/minizip/iowin32.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/minizip/mztools.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/minizip/unzip.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/minizip/zip.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsalias.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsback.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsbauth.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htscache.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htscatchurl.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htscharset.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htscore.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htscoremain.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsfilters.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsftp.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htshash.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htshelp.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsindex.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsinthash.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsjava.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htslib.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsmd5.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsmms.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsmodules.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsname.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsparse.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsrobots.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsserver.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsthread.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htstools.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsweb.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htswizard.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htswrap.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/htszlib.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/httrack.c
		  ${CMAKE_CURRENT_SOURCE_DIR}/md5.c
                PARENT_SCOPE)

set(MAIN_HEADERS ${CMAKE_CURRENT_SOURCE_DIR}/proxy/proxystrings.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/proxy/proxytrack.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/proxy/store.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/mmstrip/common.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/mmstrip/error.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/mmstrip/mms.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/minizip/
		  ${CMAKE_CURRENT_SOURCE_DIR}/minizip/crypt.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/minizip/ioapi.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/minizip/iowin32.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/minizip/mztools.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/minizip/unzip.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/minizip/zip.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsalias.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsback.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsbase.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsbasenet.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsbauth.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htscache.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htscatchurl.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htscharset.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsconfig.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htscore.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htscoremain.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsdefines.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsfilters.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsftp.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsglobal.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htshash.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htshelp.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsindex.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/hts-indextmpl.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsinthash.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsjava.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htslib.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsmd5.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsmms.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsmodules.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsname.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsnet.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsopt.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsparse.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsrobots.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsserver.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsstrings.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsthread.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htstools.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsweb.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htswizard.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htswrap.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htszlib.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htshttrack.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htshttrack-library.h
		  ${CMAKE_CURRENT_SOURCE_DIR}/htsmd5.h
                PARENT_SCOPE)



#QT4_WRAP_CPP(MAIN_HEADERS_MOC ${MAIN_HEADERS})
#QT4_WRAP_UI(MAIN_FORMS_HEADERS ${MAIN_FORMS})

# cleanup $build/*.cpp~ on "make clean"
SET_DIRECTORY_PROPERTIES(PROPERTIES
    ADDITIONAL_MAKE_CLEAN_FILES "${CMAKE_CURRENT_SOURCE_DIR}/*~")

