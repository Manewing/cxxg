set(TARGET ui)

set(HEADER_FILES
)

set(SOURCE_FILES
  ui.cpp
)

add_executable(${TARGET}
  ${HEADER_FILES}
  ${SOURCE_FILES}
)

# rogue_lib links cxxg
target_link_libraries(${TARGET}
  rogue_lib # FIXME base UI components need to be moved
)