set(SOURCES
  main.cpp
  ../../games/tetris/src/Field.cpp
  ../../games/tetris/src/Tetromino.cpp
)

set(INCLUDES
  PUBLIC ../../games/tetris/include/
)

add_cxxg_unittest(
  NAME tetris
  SOURCES ${SOURCES}
  INCLUDES ${INCLUDES}
  LIBRARIES cxxg
)
