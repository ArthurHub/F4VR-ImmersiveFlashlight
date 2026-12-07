# Checks the config spec as Mods Config FO4 VR reads it, against the config the mod ships, with the framework's checker
# (external/F4VR-CommonFramework/tools/config-spec-check/). The spec's $ tokens are the mod's texts, which the release
# ships as Interface\Translations\ImmersiveFlashlightVR_en.txt (cmake/package.cmake), so the checker reads a Data tree
# staged as the release has it: data/mod and that file. Run from the repository's root, by pre-commit and the build
# workflow:
#
#   cmake -P cmake/check-config-spec.cmake

set(NAME "ImmersiveFlashlightVR")
get_filename_component(ROOT_DIR "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(FRAMEWORK_DIR "${ROOT_DIR}/external/F4VR-CommonFramework")
set(STAGE_DIR "${ROOT_DIR}/build/spec-check")

# staged from scratch, so a file removed from data/mod is not checked from an earlier run
file(REMOVE_RECURSE "${STAGE_DIR}")
file(MAKE_DIRECTORY "${STAGE_DIR}")
file(COPY "${ROOT_DIR}/data/mod/" DESTINATION "${STAGE_DIR}")
include("${FRAMEWORK_DIR}/cmake/strings.cmake")
f4cf_write_strings_template("${ROOT_DIR}/data/strings/${NAME}_en.txt" "${STAGE_DIR}/Interface/Translations/${NAME}_en.txt")

execute_process(
  COMMAND "${FRAMEWORK_DIR}/tools/config-spec-check/ModsConfigSpecCheck.exe"
          "${STAGE_DIR}/ModsConfigFO4/Config/${NAME}"
          --data "${STAGE_DIR}"
          --file "config=${ROOT_DIR}/data/config/${NAME}.toml"
  RESULT_VARIABLE CHECK_RESULT
)
if(NOT CHECK_RESULT EQUAL 0)
  message(FATAL_ERROR "The config spec does not pass the check")
endif()
