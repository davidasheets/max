# Installs settings.json without losing the settings of an existing installation.
#
# Run at install time with these variables set:
#   MAX_SETTINGS_SOURCE  the settings.json of the source tree
#   MAX_SETTINGS_TARGET  the settings.json to install to
#   MAX_SETTINGS_MODE    MERGE (default) or OVERWRITE, the MAX_INSTALL_SETTINGS environment variable overrides it
#
# MERGE keeps every value of an installed file and only adds the sections and keys it lacks. OVERWRITE replaces the
# file as plain install(FILES) does. A missing or unreadable installed file is replaced in both modes, an unreadable one
# is kept next to it as settings.json.bak.

if(DEFINED ENV{MAX_INSTALL_SETTINGS} AND NOT "$ENV{MAX_INSTALL_SETTINGS}" STREQUAL "")
	set(MAX_SETTINGS_MODE "$ENV{MAX_INSTALL_SETTINGS}")
endif()

if(NOT MAX_SETTINGS_MODE)
	set(MAX_SETTINGS_MODE "MERGE")
endif()

string(TOUPPER "${MAX_SETTINGS_MODE}" MAX_SETTINGS_MODE)

if(NOT MAX_SETTINGS_MODE MATCHES "^(MERGE|OVERWRITE)$")
	message(FATAL_ERROR "MAX_INSTALL_SETTINGS must be MERGE or OVERWRITE, not '${MAX_SETTINGS_MODE}'.")
endif()

list(APPEND CMAKE_INSTALL_MANIFEST_FILES "${MAX_SETTINGS_TARGET}")

function(max_settings_copy reason)
	get_filename_component(target_dir "${MAX_SETTINGS_TARGET}" DIRECTORY)
	file(MAKE_DIRECTORY "${target_dir}")
	file(COPY_FILE "${MAX_SETTINGS_SOURCE}" "${MAX_SETTINGS_TARGET}")
	message(STATUS "Installing: ${MAX_SETTINGS_TARGET} (${reason})")
endfunction()

# The value of a member as JSON text, string(JSON GET) gives strings without their quotes.
function(max_settings_get_json json out_var)
	string(JSON type TYPE "${json}" ${ARGN})
	string(JSON value GET "${json}" ${ARGN})

	if(type STREQUAL "STRING")
		string(REPLACE "\\" "\\\\" value "${value}")
		string(REPLACE "\"" "\\\"" value "${value}")
		string(REPLACE "\n" "\\n" value "${value}")
		string(REPLACE "\t" "\\t" value "${value}")
		set(value "\"${value}\"")
	elseif(type STREQUAL "NULL")
		set(value "null")
	elseif(type STREQUAL "BOOLEAN")
		if(value)
			set(value "true")
		else()
			set(value "false")
		endif()
	endif()

	set(${out_var} "${value}" PARENT_SCOPE)
endfunction()

# Adds the members of the source object at the path in ARGN that the target lacks, descending into shared objects.
function(max_settings_merge)
	string(JSON count LENGTH "${source_json}" ${ARGN})

	if(count EQUAL 0)
		return()
	endif()

	math(EXPR last "${count} - 1")

	foreach(index RANGE ${last})
		string(JSON name MEMBER "${source_json}" ${ARGN} ${index})
		string(JSON source_type TYPE "${source_json}" ${ARGN} "${name}")
		string(JSON target_type ERROR_VARIABLE missing TYPE "${target_json}" ${ARGN} "${name}")

		if(missing)
			max_settings_get_json("${source_json}" value ${ARGN} "${name}")
			string(JSON target_json SET "${target_json}" ${ARGN} "${name}" "${value}")
			string(REPLACE ";" "." key "${ARGN};${name}")
			string(REGEX REPLACE "^\\." "" key "${key}")
			message(STATUS "  added ${key}")
			math(EXPR added_count "${added_count} + 1")

		elseif(source_type STREQUAL "OBJECT" AND target_type STREQUAL "OBJECT")
			max_settings_merge(${ARGN} "${name}")
		endif()
	endforeach()

	set(target_json "${target_json}" PARENT_SCOPE)
	set(added_count "${added_count}" PARENT_SCOPE)
endfunction()

if(MAX_SETTINGS_MODE STREQUAL "OVERWRITE" OR NOT EXISTS "${MAX_SETTINGS_TARGET}")
	max_settings_copy("${MAX_SETTINGS_MODE}")
	return()
endif()

file(READ "${MAX_SETTINGS_SOURCE}" source_json)
file(READ "${MAX_SETTINGS_TARGET}" target_json)

string(JSON source_type ERROR_VARIABLE source_error TYPE "${source_json}")

if(source_error OR NOT source_type STREQUAL "OBJECT")
	message(FATAL_ERROR "${MAX_SETTINGS_SOURCE} is not a JSON object: ${source_error}")
endif()

string(JSON target_type ERROR_VARIABLE target_error TYPE "${target_json}")

if(target_error OR NOT target_type STREQUAL "OBJECT")
	file(COPY_FILE "${MAX_SETTINGS_TARGET}" "${MAX_SETTINGS_TARGET}.bak")
	max_settings_copy("installed file unreadable, kept as settings.json.bak")
	return()
endif()

message(STATUS "Merging: ${MAX_SETTINGS_TARGET}")

set(added_count 0)
max_settings_merge()

if(added_count GREATER 0)
	file(WRITE "${MAX_SETTINGS_TARGET}" "${target_json}\n")
	message(STATUS "  ${added_count} new settings added, existing values kept")
else()
	message(STATUS "  up to date, existing values kept")
endif()
