# Helpers shared by the unit and the integration tests, e.g. dummy items
add_library(rogue_test_lib STATIC
  common/DataDir.cpp
  common/ItemsCommon.cpp
)
target_include_directories(rogue_test_lib PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/common
)
target_link_libraries(rogue_test_lib PUBLIC rogue_lib)
target_compile_definitions(rogue_test_lib PRIVATE
  ROGUE_DATA_DIR="${CMAKE_BINARY_DIR}/games/rogue/data"
)

# Unit tests: build their inputs in the test, read none of the game's data
set(UNIT_SOURCES
  unit/Components/BuffsTest.cpp
  unit/Components/GameExitAssemblerTest.cpp
  unit/Components/HelpersTest.cpp
  unit/Components/MessageInteractAssemblerTest.cpp
  unit/Components/TargetGroupTest.cpp
  unit/Components/WorldEntryAssemblerTest.cpp
  unit/ContextTest.cpp
  unit/CraftingSystemTest.cpp
  unit/EffectDescriptionTest.cpp
  unit/EntityDatabaseHelpersTest.cpp
  unit/EntityDatabaseTest.cpp
  unit/EntityFactoryTest.cpp
  unit/EquipmentTest.cpp
  unit/EventHubTest.cpp
  unit/GameWorldTest.cpp
  unit/HistoryTest.cpp
  unit/InventoryHandlerTest.cpp
  unit/InventoryTest.cpp
  unit/ItemDatabaseTest.cpp
  unit/ItemPrototypeTest.cpp
  unit/ItemTest.cpp
  unit/LevelDatabaseTest.cpp
  unit/LevelGeneratorTest.cpp
  unit/LootTableTest.cpp
  unit/Query/DataPathsTest.cpp
  unit/Query/FloorSurveyTest.cpp
  unit/Query/LootSourcesTest.cpp
  unit/Query/LootStatisticsTest.cpp
  unit/Query/RecipeCostTest.cpp
  unit/RandomTest.cpp
  unit/RendererTest.cpp
  unit/SerializationTest.cpp
  unit/Systems/CombatSystemTest.cpp
  unit/Systems/DeathSystemTest.cpp
  unit/Systems/LOSSystemTest.cpp
  unit/Systems/RegenSystemTest.cpp
  unit/Systems/StatsSystemTest.cpp
  unit/Systems/UnlockSystemTest.cpp
  unit/TextMarkupTest.cpp
  unit/UI/BuffsWindowTest.cpp
  unit/UI/ColorMarkupTest.cpp
  unit/UI/ControllerTest.cpp
  unit/UI/EnterDungeonTest.cpp
  unit/UI/GameWonTest.cpp
  unit/UI/HistoryWindowTest.cpp
  unit/UI/MenuTest.cpp
  unit/UI/StatsWindowTest.cpp
  unit/UI/TextBoxTest.cpp
  unit/UI/ThemeTest.cpp
  unit/UI/WordWrapTest.cpp
)

add_cxxg_unittest(
  NAME rogue
  SOURCES ${UNIT_SOURCES}
  LIBRARIES rogue_test_lib
)

# Integration tests: load the game's data from the build directory
set(INTEGRATION_SOURCES
  integration/AreaEffectsTest.cpp
  integration/ContextTest.cpp
  integration/DataRulesTest.cpp
  integration/EntitiesTest.cpp
  integration/ForgeEntitiesTest.cpp
  integration/GameSaveTest.cpp
  integration/HubTest.cpp
  integration/LevelDatabaseTest.cpp
  integration/NewPlayerTest.cpp
  integration/OldSewersTest.cpp
  integration/QueryFloorSurveyTest.cpp
  integration/QueryGameDataTest.cpp
  integration/QueryLootSourcesTest.cpp
  integration/QueryRecipeCostTest.cpp
  integration/RuneForgeFloorTest.cpp
  integration/UI/CraftingTest.cpp
  integration/UI/EnterDungeonTest.cpp
  integration/UI/InventoryTest.cpp
  integration/UI/ItemTextTest.cpp
)

add_cxxg_unittest(
  NAME rogue
  PREFIX integrationtest
  SOURCES ${INTEGRATION_SOURCES}
  LIBRARIES rogue_test_lib
)

add_dependencies(integrationtest_rogue rogue_create_data_dir)

set(DATA_DIR ${CMAKE_SOURCE_DIR}/games/rogue/data)
set(BUILD_DATA_DIR ${CMAKE_BINARY_DIR}/games/rogue/data)
set(SCHEMAS_DIR ${DATA_DIR}/schemas)
set(BUILD_SCHEMAS_DIR ${BUILD_DATA_DIR}/schemas)
set(SCRIPTS_DIR ${CMAKE_SOURCE_DIR}/games/rogue/scripts)
set(SCHEMA_VALIDATOR ${SCRIPTS_DIR}/validator.py)

function(add_schema_test)
  set(options "")
  set(oneValueArgs NAME SCHEMA RENAME)
  set(multiValueArgs JSON_FILES)

  cmake_parse_arguments(
    ARGS
    "${options}"
    "${oneValueArgs}"
    "${multiValueArgs}"
    ${ARGN}
  )

  add_cxxg_test(
    NAME rogue_json_schema_${ARGS_NAME}
    COMMAND
      ${PYTHON_EXECUTABLE} ${SCHEMA_VALIDATOR}
        --json ${ARGS_JSON_FILES}
        --schema ${ARGS_SCHEMA}
        --url "https://rogue-todo.com/"
        ${ARGS_RENAME}
  )
endfunction()


add_schema_test(
  NAME entity_db
  JSON_FILES ${BUILD_DATA_DIR}/entity_db.json
  SCHEMA ${SCHEMAS_DIR}/entity_db_schema.json
)

add_schema_test(
  NAME build_entity_db
  JSON_FILES ${BUILD_DATA_DIR}/entity_db.json
  SCHEMA ${BUILD_SCHEMAS_DIR}/entity_db_schema.json
)

add_schema_test(
  NAME item_db
  JSON_FILES ${BUILD_DATA_DIR}/item_db.json
  SCHEMA ${SCHEMAS_DIR}/item_db_schema.json
)

add_schema_test(
  NAME build_item_db
  JSON_FILES ${BUILD_DATA_DIR}/item_db.json
  SCHEMA ${BUILD_SCHEMAS_DIR}/item_db_schema.json
)

add_schema_test(
  NAME crafting_db
  JSON_FILES ${BUILD_DATA_DIR}/crafting_db.json
  SCHEMA ${SCHEMAS_DIR}/crafting_db_schema.json
)

add_schema_test(
  NAME build_crafting_db
  JSON_FILES ${BUILD_DATA_DIR}/crafting_db.json
  SCHEMA ${BUILD_SCHEMAS_DIR}/crafting_db_schema.json
)

add_schema_test(
  NAME level_db
  JSON_FILES ${BUILD_DATA_DIR}/level_db.json
  SCHEMA ${SCHEMAS_DIR}/level_db_schema.json
)

add_schema_test(
  NAME build_level_db
  JSON_FILES ${BUILD_DATA_DIR}/level_db.json
  SCHEMA ${BUILD_SCHEMAS_DIR}/level_db_schema.json
)

add_schema_test(
  NAME game_config
  JSON_FILES ${BUILD_DATA_DIR}/game_config.json
             ${BUILD_DATA_DIR}/test_game_config.json
  SCHEMA ${SCHEMAS_DIR}/game_config_schema.json
)

add_schema_test(
  NAME build_game_config
  JSON_FILES ${BUILD_DATA_DIR}/game_config.json
             ${BUILD_DATA_DIR}/test_game_config.json
  SCHEMA ${BUILD_SCHEMAS_DIR}/game_config_schema.json
)

file(GLOB_RECURSE LEVEL_FILES ${DATA_DIR}/levels/*.json)

add_schema_test(
  NAME level_configs
  JSON_FILES ${LEVEL_FILES}
  SCHEMA ${SCHEMAS_DIR}/level_config_schema.json
)

add_schema_test(
  NAME build_level_configs
  JSON_FILES ${LEVEL_FILES}
  SCHEMA ${BUILD_SCHEMAS_DIR}/level_config_schema.json
)

# rogue_query reads the build's data; each test runs one of its commands
set(ROGUE_QUERY ${CMAKE_BINARY_DIR}/games/rogue/rogue_query --data ${BUILD_DATA_DIR})

add_cxxg_test(
  NAME rogue_query_items
  COMMAND ${ROGUE_QUERY} items
)

add_cxxg_test(
  NAME rogue_query_item
  COMMAND ${ROGUE_QUERY} item Blueberry
)

add_cxxg_test(
  NAME rogue_query_tables
  COMMAND ${ROGUE_QUERY} tables
)

add_cxxg_test(
  NAME rogue_query_loot
  COMMAND ${ROGUE_QUERY} loot common_chest 1000
)

add_cxxg_test(
  NAME rogue_query_entity
  COMMAND ${ROGUE_QUERY} entity common_vase 100
)

add_cxxg_test(
  NAME rogue_query_users
  COMMAND ${ROGUE_QUERY} users common_crafting
)

add_cxxg_test(
  NAME rogue_query_sources
  COMMAND ${ROGUE_QUERY} sources "Rune Dust" 100
)

add_cxxg_test(
  NAME rogue_query_floors
  COMMAND ${ROGUE_QUERY} floors old_sewers 10
)

add_cxxg_test(
  NAME rogue_query_recipe
  COMMAND ${ROGUE_QUERY} recipe "Orb of Vitality" 2 --craft "Nature Brew"
)

# Sanity check: create every item many times
add_cxxg_test(
  NAME rogue_query_create_all
  COMMAND ${ROGUE_QUERY} create-all 1000
)

# The JSON output parses, scripts and the loot viewer read it
foreach(QUERY "items" "item;Blueberry" "tables" "loot;common_chest;100"
        "entity;common_vase;10" "users;common_crafting" "sources;Blueberry;10"
        "floors;arachnoth_brood;3" "recipe;Iron Sword;1"
        "recipe;Iron Sword;1;--breakables")
  string(REPLACE ";" "_" QUERY_NAME "${QUERY}")
  add_cxxg_test(
    NAME rogue_query_json_${QUERY_NAME}
    COMMAND ${PYTHON_EXECUTABLE} -c
      "import json, subprocess, sys; json.loads(subprocess.check_output(sys.argv[1:]))"
      ${ROGUE_QUERY} ${QUERY} --json
  )
endforeach()
