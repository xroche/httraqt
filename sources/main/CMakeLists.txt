#CMakeLists.txt

set(MAIN_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/translator.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/htinterface.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/options.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/acceptrows.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/announce.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/cookiesjar.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/proxyfield.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/mnemonic.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/focusring.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/heading.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/systemproxy.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/loginbundle.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/relogin.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/scanrules.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/liveedit.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/httraqt.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/httraqt_lang.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/httraqt_login.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/httraqt_project.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/httraqt_settings.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/messagebox.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/AboutDialog.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/buttonPanel.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/ConfirmTab.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/FinalTab.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/InsertUrlDialog.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/main.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/smokehook.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/NewProjTab.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/OptionsTab.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/ProgressTab.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/StartTab.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/transferrow.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/TransferDialog.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/LinkDialog.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/LogDialog.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/stoprequest.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/enginepause.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/mirrorlock.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/droppedurls.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/addurls.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/mirrorend.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/urllogin.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/progresstext.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/enginelog.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/resourcedirs.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/usersettings.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/projectfiles.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/engineinfo.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/catalogs.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/qtcatalog.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/wini.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/fitscreen.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/emphasis.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/attention.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/readablehelp.cpp
                PARENT_SCOPE)

set(MAIN_HEADERS ${CMAKE_CURRENT_SOURCE_DIR}/includes/httraqt.h
                ${CMAKE_CURRENT_SOURCE_DIR}/includes/htinterface.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/options.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/acceptrows.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/cookiesjar.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/proxyfield.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/mnemonic.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/focusring.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/heading.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/smokehook.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/systemproxy.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/translator.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/AboutDialog.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/buttonPanel.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/FinalTab.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/InsertUrlDialog.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/NewProjTab.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/ProgressTab.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/TransferDialog.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/LinkDialog.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/linklabel.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/LogDialog.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/ConfirmTab.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/OptionsTab.h
                 ${CMAKE_CURRENT_SOURCE_DIR}/includes/StartTab.h
                PARENT_SCOPE)

set(MAIN_FORMS  ${CMAKE_CURRENT_SOURCE_DIR}/forms/AboutDialog.ui
                ${CMAKE_CURRENT_SOURCE_DIR}/forms/buttonPanel.ui
                ${CMAKE_CURRENT_SOURCE_DIR}/forms/ConfirmTab.ui
                ${CMAKE_CURRENT_SOURCE_DIR}/forms/FinalTab.ui
                ${CMAKE_CURRENT_SOURCE_DIR}/forms/InsertUrlDialog.ui
                ${CMAKE_CURRENT_SOURCE_DIR}/forms/mainForm.ui
                ${CMAKE_CURRENT_SOURCE_DIR}/forms/NewProjTab.ui 
                ${CMAKE_CURRENT_SOURCE_DIR}/forms/OptionsTab.ui
                ${CMAKE_CURRENT_SOURCE_DIR}/forms/ProgressTab.ui 
                ${CMAKE_CURRENT_SOURCE_DIR}/forms/StartTab.ui
                PARENT_SCOPE)



# cleanup $build/*.cpp~ on "make clean"
SET_DIRECTORY_PROPERTIES(PROPERTIES
    ADDITIONAL_MAKE_CLEAN_FILES "${CMAKE_CURRENT_SOURCE_DIR}/*~")

