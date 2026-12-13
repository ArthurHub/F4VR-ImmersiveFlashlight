# The mod's unit tests, run with ctest on the build machine with no game, built of the framework's test pieces
# (external/FO4-CommonFramework/docs/mod-tests.md). The tests of this folder test the mod's plain-std sources, with
# no PCH, F4SE or CommonLibF4: keep pure logic in such files, so it is tested this way. The tests of linked/ are linked
# with the framework and CommonLibF4. e2e/ is the in-game suite, run with pytest, and not part of these.
# A test file is named *Tests.cpp, its name unique across the folders, and the mod's name and its folder start each
# test's CTest name ("ImmersiveFlashlightVR: linked: Texts: ..."), the tree of the VS Code Testing panel.

if(NOT TARGET F4CF::test_main)
  message(FATAL_ERROR ">> Catch2 not found for the unit tests. Add \"catch2\" to vcpkg.json, or configure with -DMOD_BUILD_TESTS=OFF.")
endif()

# >>> The plain-std tests: each source under test is compiled here by itself
add_executable(${PROJECT_NAME}_tests
  FlashlightGripRulesTests.cpp
  FlashlightLocationRulesTests.cpp
  NpcDetectionMathTests.cpp
  ShadowDistanceRulesTests.cpp
  # the plain-std sources under test, as ${SOURCE_DIR}/<file>.cpp
  ${SOURCE_DIR}/FlashlightGripRules.cpp
  ${SOURCE_DIR}/FlashlightLocationRules.cpp
  ${SOURCE_DIR}/NpcDetectionMath.cpp
  ${SOURCE_DIR}/ShadowDistanceRules.cpp
)

# No link-time optimization, which the framework's test pieces are not compiled for
set_target_properties(${PROJECT_NAME}_tests PROPERTIES INTERPROCEDURAL_OPTIMIZATION OFF)
target_compile_features(${PROJECT_NAME}_tests PRIVATE cxx_std_23)
target_include_directories(${PROJECT_NAME}_tests PRIVATE ${SOURCE_DIR})
target_compile_options(${PROJECT_NAME}_tests PRIVATE /utf-8 /permissive- /W4 /external:anglebrackets /external:W0)
target_link_libraries(${PROJECT_NAME}_tests PRIVATE F4CF::test_main)

f4cf_discover_tests_by_folder(${PROJECT_NAME}_tests PREFIX ${PROJECT_NAME})


# >>> The tests of linked/. There is no game in the process: F4CF::test_no_game sets REL::NO_GAME, so a game address
# resolves into a range that cannot be used, and a test that calls the game fails with an access violation.
add_executable(${PROJECT_NAME}_linked_tests
  linked/ConfigTests.cpp
  linked/TextsTests.cpp
  # the mod's sources under test, as ${SOURCE_DIR}/<file>.cpp
  ${SOURCE_DIR}/Config.cpp
  # the mod's embedded resources, which the tests read from the executable as the mod does from its DLL
  ${BUILD_DIR}/resources.rc
)

# No link-time optimization, which the framework's test pieces are not compiled for
set_target_properties(${PROJECT_NAME}_linked_tests PROPERTIES INTERPROCEDURAL_OPTIMIZATION OFF)
target_compile_features(${PROJECT_NAME}_linked_tests PRIVATE cxx_std_23)
target_compile_definitions(${PROJECT_NAME}_linked_tests PRIVATE _UNICODE)
target_include_directories(${PROJECT_NAME}_linked_tests PRIVATE ${BUILD_DIR}/include ${SOURCE_DIR})
target_precompile_headers(${PROJECT_NAME}_linked_tests PRIVATE ${SOURCE_DIR}/PCH.h)
target_compile_options(${PROJECT_NAME}_linked_tests PRIVATE /utf-8 /permissive- /W4 /external:anglebrackets /external:W0)
target_link_libraries(${PROJECT_NAME}_linked_tests PRIVATE F4CF::framework F4CF::test_main F4CF::test_no_game F4CF::test_texts delayimp)
# the files the tests read: the mod's English, with its translations beside it, the code and config spec that
# show its keys, and the config spec whose defaults and settings the config tests check against the shipped config
target_compile_definitions(${PROJECT_NAME}_linked_tests PRIVATE
  MOD_STRINGS_EN="${ROOT_DIR}/data/strings/${PROJECT_NAME}_en.txt"
  MOD_SOURCE_DIR="${SOURCE_DIR}"
  MOD_SPEC_DIR="${ROOT_DIR}/data/mod/ModsConfigFO4/Config/${PROJECT_NAME}"
)

# openvr_api.dll is in the game's folder and not here, and the executable would not start without it. So it is
# loaded on its first call, which no test makes. Release drops the unused import whole, hence the ignored warning.
target_link_options(${PROJECT_NAME}_linked_tests PRIVATE /DELAYLOAD:openvr_api.dll /IGNORE:4199)

f4cf_discover_tests_by_folder(${PROJECT_NAME}_linked_tests PREFIX ${PROJECT_NAME})
