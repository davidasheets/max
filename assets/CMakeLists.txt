install(FILES "LICENSE" DESTINATION ${GAME_INSTALL_PATH})
install(FILES "PATCHES.RES" DESTINATION ${GAME_INSTALL_PATH})

# MERGE keeps the values of an installed settings.json and only adds new settings, OVERWRITE replaces the file. The
# MAX_INSTALL_SETTINGS environment variable overrides this when installing.
set(MAX_INSTALL_SETTINGS "MERGE" CACHE STRING "How to install settings.json over an existing one: MERGE or OVERWRITE")
set_property(CACHE MAX_INSTALL_SETTINGS PROPERTY STRINGS MERGE OVERWRITE)

install(CODE "
	set(MAX_SETTINGS_SOURCE \"${CMAKE_CURRENT_SOURCE_DIR}/settings.json\")
	set(MAX_SETTINGS_TARGET \"${GAME_INSTALL_PATH}\")
	if(NOT IS_ABSOLUTE \"\${MAX_SETTINGS_TARGET}\")
		set(MAX_SETTINGS_TARGET \"\${CMAKE_INSTALL_PREFIX}/\${MAX_SETTINGS_TARGET}\")
	endif()
	set(MAX_SETTINGS_TARGET \"\$ENV{DESTDIR}\${MAX_SETTINGS_TARGET}/settings.json\")
	set(MAX_SETTINGS_MODE \"${MAX_INSTALL_SETTINGS}\")
")
install(SCRIPT "${CMAKE_SOURCE_DIR}/cmake/scripts/install_settings.cmake")
install(FILES "language.json" DESTINATION ${GAME_INSTALL_PATH})
install(FILES "maxint.json" DESTINATION ${GAME_INSTALL_PATH})
install(FILES "help.json" DESTINATION ${GAME_INSTALL_PATH})

if(MINGW)
	install(FILES ".portable" DESTINATION ${GAME_INSTALL_PATH})
endif()
