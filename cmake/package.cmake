# Package the mod into a versioned .7z file, run by the 'package_mod' target (see CMakeLists.txt).
# Any configuration can be packaged, but a non-Release archive has the configuration in its name so it can't pass for a release.

string(TOLOWER "${CONFIG}" CONFIG_LOWER)
set(PACKAGE_CONFIG_SUFFIX "")
if(NOT CONFIG_LOWER STREQUAL "release")
  set(PACKAGE_CONFIG_SUFFIX " - ${CONFIG}")
endif()

set(PACKAGE_DIR "${BUILD_DIR}/package")
set(PACKAGE_STAGE_DIR "${PACKAGE_DIR}/stageing")
set(PACKAGE_STAGE_PLUGINS_DIR "${PACKAGE_STAGE_DIR}/F4SE/Plugins")
string(TIMESTAMP PACKAGE_DATE "%Y%m%d")
set(TARGET_ZIP "${PACKAGE_DIR}/${PROJECT_FRIENDLY_NAME} - v${PROJECT_VERSION} - ${PACKAGE_DATE}${PACKAGE_CONFIG_SUFFIX}.7z")

message("Packaging ${CONFIG} build into '${TARGET_ZIP}'")

# Stage from scratch every time. Copying only ever adds files, so a mesh or texture that was renamed
# or deleted since the last packaged build would keep shipping out of the previous build's leftovers.
file(REMOVE_RECURSE "${PACKAGE_STAGE_DIR}")
file(MAKE_DIRECTORY "${PACKAGE_STAGE_PLUGINS_DIR}")
file(COPY "${ROOT_DIR}/data/mod/" DESTINATION "${PACKAGE_STAGE_DIR}")
file(COPY "${TARGET_FILE}" DESTINATION "${PACKAGE_STAGE_PLUGINS_DIR}")
file(COPY "${TARGET_PDB_FILE}" DESTINATION "${PACKAGE_STAGE_PLUGINS_DIR}")

# The English of the mod and of the framework in one file, named as the mod is: the template a translation is made
# from, as Interface\Translations\<name>_<language>.txt, and where Mods Config FO4 VR looks up the config spec's tokens
include("${FRAMEWORK_DIR}/cmake/strings.cmake")
f4cf_write_strings_template("${ROOT_DIR}/data/strings/${PROJECT_NAME}_en.txt" "${PACKAGE_STAGE_DIR}/Interface/Translations/${PROJECT_NAME}_en.txt")

# Drop any archive from an earlier build of the same version+date so a failed pack can't leave the
# previous .7z sitting there looking like the new one, then fail the build if packing didn't work.
file(REMOVE "${TARGET_ZIP}")
execute_process(
  COMMAND ${CMAKE_COMMAND} -E tar cf "${TARGET_ZIP}" --format=7zip -- .
  WORKING_DIRECTORY "${PACKAGE_STAGE_DIR}"
  RESULT_VARIABLE PACKAGE_RESULT
)
if(NOT PACKAGE_RESULT EQUAL 0)
  message(FATAL_ERROR "Failed to package build into '${TARGET_ZIP}' (exit code: ${PACKAGE_RESULT})")
endif()
