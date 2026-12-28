include(versions)
include(FetchContent)

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/../dependencies/${GTEST_FILE})
	file(${GTEST_HASH_TYPE} ${CMAKE_CURRENT_SOURCE_DIR}/../dependencies/${GTEST_FILE} GTEST_FILE_HASH)

	if(${GTEST_FILE_HASH} STREQUAL ${GTEST_HASH})
		set(GTEST_URI file://${CMAKE_CURRENT_SOURCE_DIR}/../dependencies/${GTEST_FILE})
	endif()
endif()

FetchContent_Declare(
	GTest
	QUIET
	TIMEOUT 60
	URL ${GTEST_URI}
	URL_HASH ${GTEST_HASH_TYPE}=${GTEST_HASH}
	DOWNLOAD_EXTRACT_TIMESTAMP FALSE
	OVERRIDE_FIND_PACKAGE
)

set(GTEST_FORCE_SHARED_CRT ON CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(GTest)

add_executable(
    max_tests
    test_main.cpp
    smartpointer.cpp
    smartlist.cpp
    smartarray.cpp
    sortedarray.cpp
    registerarray.cpp
    ../src/registerarray.cpp
    smartfile.cpp
    ../src/smartfile.cpp
    crc32.cpp
    ../src/crc32.cpp
    atomicfile.cpp
    ../src/atomicfile.cpp
    maxmaterial.cpp
    ../src/maxmaterialsolver.cpp
    smartobjectarray.cpp
    smartstring.cpp
    randommap.cpp
    ../src/randommap.cpp
    bugreportfolder.cpp
    ../src/bugreportfolder.cpp
    leadalerts.cpp
    scoutmap.cpp
    ../src/scoutmap.cpp
    automovetime.cpp
    ../src/automovetime.cpp
    controlgroups.cpp
    ../src/controlgroups.cpp
    rallypoints.cpp
    ../src/rallypoints.cpp
    buildingsetlayout.cpp
    ../src/buildingsetlayout.cpp
    factorystate.cpp
    ../src/factorystate.cpp
    buttonpicture.cpp
    ../src/buttonpicture.cpp
    researchcost.cpp
    ../src/researchcost.cpp
    taskorder.cpp
    ../src/taskorder.cpp
    unitmenulayout.cpp
    ../src/unitmenulayout.cpp
    settingslayout.cpp
    ../src/settingslayout.cpp
    researchbalance.cpp
    ../src/researchbalance.cpp
    displaymemory.cpp
    ../src/displaymemory.cpp
    messagekinds.cpp
    ../src/messagekinds.cpp
    attackmarkers.cpp
    ../src/attackmarkers.cpp
    attackhistory.cpp
    ../src/attackhistory.cpp
    mousewheel.cpp
    sentrytargets.cpp
    ../src/sentrytargets.cpp
    footprint.cpp
    ../src/footprint.cpp
    builderseries.cpp
    ../src/builderseries.cpp
    surveylanes.cpp
    ../src/surveylanes.cpp
    aiautostrategy.cpp
    ../src/aiautostrategy.cpp
    aienemymodel.cpp
    ../src/aienemymodel.cpp
    aiexchange.cpp
    ../src/aiexchange.cpp
    aifortress.cpp
    ../src/aifortress.cpp
    airangerace.cpp
    ../src/airangerace.cpp
    favoriterules.cpp
    ../src/favoriterules.cpp
    supplyrules.cpp
    ../src/supplyrules.cpp
    aichokepoint.cpp
    ../src/aichokepoint.cpp
    towerchain.cpp
    ../src/towerchain.cpp
    openingrules.cpp
    aistores.cpp
    ../src/aistores.cpp
    builderjobs.cpp
    ../src/builderjobs.cpp
    fogmemory.cpp
    ../src/fogmemory.cpp
    turnevents.cpp
    ../src/turnevents.cpp
    rangeoutline.cpp
    ../src/rangeoutline.cpp
    ../src/openingrules.cpp
    pointsrace.cpp
    ../src/pointsrace.cpp
    turnrecord.cpp
    ../src/turnrecord.cpp
    gamerecordfolder.cpp
    ../src/gamerecordfolder.cpp
    gamereplay.cpp
    ../src/gamereplay.cpp
    strategicview.cpp
    ../src/strategicview.cpp
    pathlines.cpp
    ../src/pathlines.cpp
    gzip.cpp
    ../src/gzip.cpp
    networkrules.cpp
    ../src/networkrules.cpp
    aidifficulty.cpp
    ../src/aidifficulty.cpp
    transportmatch.cpp
    ../src/transportmatch.cpp
    aicommander.cpp
    ../src/aicommander_core.cpp
    ../src/net_packet.cpp
    ${CMAKE_BINARY_DIR}/generated/resourcetable.cpp
    utf8.cpp
    ../src/utf8.cpp
    textwrap.cpp
    ../src/textwrap.cpp
    icu.cpp
    ../src/rpk/rpk_res.cpp
)

if(NOT BUILD_SHARED_LIBS)
	target_link_options(max_tests PRIVATE ${MAX_STATIC_LINK_OPTIONS})
	target_link_libraries(max_tests PRIVATE ${${PROJECT_NAME}_deps})
else()
	target_link_libraries(max_tests PRIVATE ${${PROJECT_NAME}_deps})
endif()

target_include_directories(max_tests PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/src
	${CMAKE_BINARY_DIR}/generated
	${GAME_INCLUDES}
)

target_link_libraries(max_tests PRIVATE gtest)

# the tests of random maps and the map editor use the original maps when they are in this folder or in $MAX_DATA
target_compile_definitions(max_tests PRIVATE MAX_TESTS_ORIGINAL_MAPS="${CMAKE_CURRENT_SOURCE_DIR}/original-maps")

include(GoogleTest)

if(MINGW AND BUILD_SHARED_LIBS)
    add_custom_command(TARGET max_tests POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_RUNTIME_DLLS:max_tests>" "$<TARGET_FILE_DIR:max_tests>"
        COMMAND_EXPAND_LISTS
    )
endif()

gtest_discover_tests(max_tests PROPERTIES
	LABELS "unit tests"
	DISCOVERY_TIMEOUT 240
)

# The tests in game/ use the units, lists and settings of the game itself: they link everything the game is made of but
# its main function. The link time optimised build of the AI test games leaves them out, it would optimise all twice.
if(NOT MAX_ENABLE_LTO)
	add_executable(
	    max_game_tests
	    test_main.cpp
	    game/gametest.cpp
	    game/aidefaults.cpp
	    game/aifavorite.cpp
	    game/aiopening.cpp
	    game/airesearch.cpp
	    game/airules.cpp
	    game/aistyle.cpp
	    game/autotransfer.cpp
	    game/behaviordefaults.cpp
	    game/builderorders.cpp
	    game/autoreason.cpp
	    game/buildhotkeys.cpp
	    game/builderpickup.cpp
	    game/cellselection.cpp
	    game/combatcycle.cpp
	    game/eventspanel.cpp
	    game/fontwidths.cpp
	    game/screenlayout.cpp
	    game/constructorblocks.cpp
	    game/cyclebuttons.cpp
	    game/computerloadout.cpp
	    game/economyreport.cpp
	    game/elimination.cpp
	    game/enemyrange.cpp
	    game/buildwait.cpp
	    game/mapedge.cpp
	    game/mapmarks.cpp
	    game/unitmenus.cpp
	    game/fillarrival.cpp
	    game/fogmemory.cpp
	    game/grouporders.cpp
	    game/hotkeys.cpp
	    game/idlecost.cpp
	    game/ignoredunits.cpp
	    game/loadout.cpp
	    game/materials.cpp
	    game/transferproxy.cpp
	    game/maxmaterialkept.cpp
	    game/missionfile.cpp
	    game/recordchoice.cpp
	    game/recordmap.cpp
	    game/repairupgrade.cpp
	    game/rulesstate.cpp
	    game/savedstates.cpp
	    game/savequeue.cpp
	    game/sentryfire.cpp
	    game/sentrymodes.cpp
	    game/stopdanger.cpp
	    game/settingsfile.cpp
	    game/settingspages.cpp
	    game/surveycoordination.cpp
	    game/teamnumerals.cpp
	    game/texts.cpp
	    game/unitorders.cpp
	    game/waypoints.cpp
	    game/whynot.cpp
	    "$<FILTER:$<TARGET_OBJECTS:${PROJECT_NAME}>,EXCLUDE,[/\\\\]main\\.cpp\\.>"
	)

	if(NOT BUILD_SHARED_LIBS)
		target_link_options(max_game_tests PRIVATE ${MAX_STATIC_LINK_OPTIONS})
	endif()

	target_link_libraries(max_game_tests PRIVATE ${${PROJECT_NAME}_deps} gtest)

	target_include_directories(max_game_tests PRIVATE
		${CMAKE_CURRENT_SOURCE_DIR}/../src
		${CMAKE_BINARY_DIR}/generated
		${GAME_INCLUDES}
	)

	if(MINGW AND BUILD_SHARED_LIBS)
		add_custom_command(TARGET max_game_tests POST_BUILD
			COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_RUNTIME_DLLS:max_game_tests>"
				"$<TARGET_FILE_DIR:max_game_tests>"
			COMMAND_EXPAND_LISTS
		)
	endif()

	gtest_discover_tests(max_game_tests PROPERTIES
		LABELS "unit tests"
		DISCOVERY_TIMEOUT 240
	)
endif()
