#include <Field.h>
#include <Tetromino.h>
#include <gtest/gtest.h>

#include <set>
#include <utility>

namespace {

using cxxg::types::Position;

// Indices of the shapes used below, see Tetromino.cpp
constexpr unsigned SquareIdx = 2;
constexpr unsigned LineIdx = 3;

Tetromino createAt(unsigned ShapeIdx, Position Pos) {
  auto T = Tetromino::create(cxxg::types::Color::RED, ShapeIdx);
  T.setPosition(Pos);
  return T;
}

/// Returns the positions of all cells of the tetromino
std::set<std::pair<int, int>> getCells(const Tetromino &T) {
  std::set<std::pair<int, int>> Cells;
  for (auto [Pos, Char] : T) {
    EXPECT_EQ(Char, '#');
    Cells.insert({Pos.X, Pos.Y});
  }
  return Cells;
}

TEST(TetrominoTest, EveryShapeHasFourCellsInEveryRotation) {
  for (unsigned ShapeIdx = 0; ShapeIdx < Tetromino::NumShapes; ShapeIdx++) {
    auto T = Tetromino::create(cxxg::types::Color::RED, ShapeIdx);
    for (auto Rot : Tetromino::Rotations) {
      T.setRotation(Rot);
      EXPECT_EQ(getCells(T).size(), 4u)
          << "shape " << ShapeIdx << " rotation " << static_cast<int>(Rot);
    }
  }
}

TEST(TetrominoTest, CellsFollowThePosition) {
  auto T = createAt(LineIdx, {0, 0});
  const std::set<std::pair<int, int>> Ref = {{0, 2}, {1, 2}, {2, 2}, {3, 2}};
  EXPECT_EQ(getCells(T), Ref);

  T.setPosition({5, 3});
  const std::set<std::pair<int, int>> RefMoved = {
      {5, 5}, {6, 5}, {7, 5}, {8, 5}};
  EXPECT_EQ(getCells(T), RefMoved);

  T += Position{-5, -3};
  EXPECT_EQ(getCells(T), Ref);
}

TEST(TetrominoTest, RotateWrapsAroundInBothDirections) {
  auto T = Tetromino::create(cxxg::types::Color::RED, LineIdx);
  EXPECT_EQ(T.getRotation(), Tetromino::Rotation::Up);

  T.rotate(1);
  EXPECT_EQ(T.getRotation(), Tetromino::Rotation::Right);
  T.rotate(3);
  EXPECT_EQ(T.getRotation(), Tetromino::Rotation::Up);
  T.rotate(-1);
  EXPECT_EQ(T.getRotation(), Tetromino::Rotation::Left);
  T.rotate(5);
  EXPECT_EQ(T.getRotation(), Tetromino::Rotation::Up);
  T.rotate(-6);
  EXPECT_EQ(T.getRotation(), Tetromino::Rotation::Down);
}

TEST(TetrominoTest, RotatedLineIsVertical) {
  auto T = createAt(LineIdx, {0, 0});
  T.setRotation(Tetromino::Rotation::Right);

  auto Cells = getCells(T);
  ASSERT_EQ(Cells.size(), 4u);
  const int X = Cells.begin()->first;
  std::set<int> Rows;
  for (auto [CellX, CellY] : Cells) {
    EXPECT_EQ(CellX, X);
    Rows.insert(CellY);
  }
  EXPECT_EQ(Rows, (std::set<int>{0, 1, 2, 3}));
}

TEST(TetrominoTest, FourRotationsOfAPositionAreTheIdentity) {
  for (int Y = 0; Y < 4; Y++) {
    for (int X = 0; X < 4; X++) {
      Position Pos = {X, Y};
      for (int Count = 0; Count < 4; Count++) {
        Pos = Tetromino::rotate(Pos, Tetromino::Rotation::Right);
        EXPECT_TRUE(0 <= Pos.X && Pos.X < 4 && 0 <= Pos.Y && Pos.Y < 4);
      }
      EXPECT_EQ(Pos, (Position{X, Y}));
    }
  }
}

TEST(FieldTest, InBounds) {
  Field F(/*Width=*/4, /*Height=*/6);
  EXPECT_EQ(F.getNumLines(), 6u);

  EXPECT_TRUE(F.inBounds(Position{0, 0}));
  EXPECT_TRUE(F.inBounds(Position{3, 5}));
  EXPECT_FALSE(F.inBounds(Position{-1, 0}));
  EXPECT_FALSE(F.inBounds(Position{0, -1}));
  EXPECT_FALSE(F.inBounds(Position{4, 0}));
  EXPECT_FALSE(F.inBounds(Position{0, 6}));

  // The line fills the full width
  EXPECT_TRUE(F.inBounds(createAt(LineIdx, {0, 0})));
  EXPECT_FALSE(F.inBounds(createAt(LineIdx, {1, 0})));
  EXPECT_FALSE(F.inBounds(createAt(LineIdx, {-1, 0})));
  EXPECT_TRUE(F.inBounds(createAt(LineIdx, {0, 3})));
  EXPECT_FALSE(F.inBounds(createAt(LineIdx, {0, 4})));
}

TEST(FieldTest, PlacedTetrominoCollides) {
  Field F(/*Width=*/4, /*Height=*/6);
  auto Square = createAt(SquareIdx, {0, 0});
  EXPECT_FALSE(F.collides(Square));

  F.place(Square);
  EXPECT_TRUE(F.collides(Square));

  // The square covers the rows 1 and 2, the line the row 2 of its shape
  EXPECT_TRUE(F.collides(createAt(LineIdx, {0, 0})));
  EXPECT_TRUE(F.collides(createAt(LineIdx, {0, -1})));
  EXPECT_FALSE(F.collides(createAt(LineIdx, {0, 1})));
}

TEST(FieldTest, FullLinesAreDetected) {
  Field F(/*Width=*/4, /*Height=*/6);
  EXPECT_TRUE(F.getFullLines().empty());

  F.place(createAt(SquareIdx, {0, 0}));
  EXPECT_TRUE(F.getFullLines().empty());
  EXPECT_FALSE(F.isLineFull(1));

  F.place(createAt(LineIdx, {0, 3}));
  EXPECT_TRUE(F.isLineFull(5));
  EXPECT_EQ(F.getFullLines(), (std::vector<unsigned>{5}));
}

TEST(FieldTest, RemovingFullLinesMovesTheRestDown) {
  Field F(/*Width=*/4, /*Height=*/6);
  // Square in the rows 1 and 2, full lines in the rows 3 and 5
  F.place(createAt(SquareIdx, {0, 0}));
  F.place(createAt(LineIdx, {0, 1}));
  F.place(createAt(LineIdx, {0, 3}));
  EXPECT_EQ(F.getFullLines(), (std::vector<unsigned>{3, 5}));

  F.removeFullLines();
  EXPECT_EQ(F.getNumLines(), 6u);
  EXPECT_TRUE(F.getFullLines().empty());

  // The square moved down by the two full lines below it, to the rows 3 and
  // 4. A line at Y covers the row Y + 2.
  EXPECT_FALSE(F.collides(createAt(LineIdx, {0, -1})));
  EXPECT_FALSE(F.collides(createAt(LineIdx, {0, 0})));
  EXPECT_TRUE(F.collides(createAt(LineIdx, {0, 1})));
  EXPECT_TRUE(F.collides(createAt(LineIdx, {0, 2})));
  EXPECT_FALSE(F.collides(createAt(LineIdx, {0, 3})));
}

TEST(FieldTest, RainbowLineIsFull) {
  Field F(/*Width=*/4, /*Height=*/6);
  F.animateRainbowLine(2, /*AnimTick=*/1);
  EXPECT_TRUE(F.isLineFull(2));
  EXPECT_EQ(F.getFullLines(), (std::vector<unsigned>{2}));
}

} // namespace
