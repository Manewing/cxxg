#include "Common.h"

namespace {

TEST(cxxg, Colors) {
  // create row
  ::cxxg::Row Row(10);
  ::std::stringstream SS;

  // for generating references
  ::std::stringstream Ref;
  ::std::vector<::cxxg::types::TermColor> ColorRef;
  ColorRef.resize(10, ::cxxg::types::Color::NONE);

  // check that init worked correctly
  EXPECT_EQ(Row.getColorInfo(), ColorRef) << "RowColorInit";

  // check adding new color works correctly
  Row[0] << ::cxxg::types::Color::BLUE << "test";
  ::std::fill(ColorRef.begin(), ColorRef.begin() + 4,
              ::cxxg::types::Color::BLUE);
  EXPECT_EQ(Row.getColorInfo(), ColorRef) << "RowBasicColor";

  // check adding new color with positive offset works correctly
  Row[8] << ::cxxg::types::Color::GREEN << "test";
  ::std::fill(ColorRef.begin() + 8, ColorRef.end(),
              ::cxxg::types::Color::GREEN);
  EXPECT_EQ(Row.getColorInfo(), ColorRef) << "RowOffsetPositive";

  // check adding new color with negative offset works correctly
  Row[-2] << ::cxxg::types::Color::RED << "test";
  ::std::fill(ColorRef.begin(), ColorRef.begin() + 2,
              ::cxxg::types::Color::RED);
  EXPECT_EQ(Row.getColorInfo(), ColorRef) << "RowOffsetNegative";

  // check clear
  Row.clear();
  ::std::fill(ColorRef.begin(), ColorRef.begin(), ::cxxg::types::Color::NONE);

  // check output
  Row[0] << ::cxxg::types::Color::RED << "test";
  Row[1] = ::cxxg::types::Color::GREEN;
  Row[2] = ::cxxg::types::Color::BLUE;
  Row.dump(SS);
  Ref << "\x1B[0m\x1B[38;2;255;25;25mt\x1B[0m\x1B[38;2;25;255;25me\x1B[0m\x1B["
         "38;2;80;80;255ms\x1B[0m\x1B[38;2;255;25;25mt\x1B[0m      \x1B[0m";
  EXPECT_EQ(SS.str(), Ref.str()) << "RowColoredOutput";
}

TEST(cxxg, SetColor) {
  const ::cxxg::types::TermColor None = ::cxxg::types::Color::NONE;
  const ::cxxg::types::TermColor Red = ::cxxg::types::Color::RED;
  using ColorInfo = ::std::vector<::cxxg::types::TermColor>;

  // start is included, end is excluded
  {
    ::cxxg::Row Row(6);
    Row.setColor(2, 4, Red);
    EXPECT_EQ(Row.getColorInfo(), ColorInfo({None, None, Red, Red, None, None}))
        << "RowSetColor";
  }

  // positions outside of the row are ignored
  {
    ::cxxg::Row Row(6);
    Row.setColor(-3, 1, Red);
    Row.setColor(5, 20, Red);
    EXPECT_EQ(Row.getColorInfo(), ColorInfo({Red, None, None, None, None, Red}))
        << "RowSetColorOutOfRange";
  }

  // empty and inverted intervals do not change anything
  {
    ::cxxg::Row Row(6);
    Row.setColor(3, 3, Red);
    Row.setColor(4, 2, Red);
    Row.setColor(-5, -1, Red);
    Row.setColor(6, 9, Red);
    EXPECT_EQ(Row.getColorInfo(), ColorInfo(6, None)) << "RowSetColorEmpty";
  }

  // screen: bottom row is included, bottom column is excluded
  {
    ::std::stringstream SS;
    ::cxxg::Screen Screen(::cxxg::types::Size{4, 4}, SS, false);
    Screen.setColor({1, 1}, {3, 2}, Red);
    const auto &ConstScreen = Screen;
    EXPECT_EQ(ConstScreen[0].getColorInfo(), ColorInfo(4, None));
    EXPECT_EQ(ConstScreen[1].getColorInfo(), ColorInfo({None, Red, Red, None}));
    EXPECT_EQ(ConstScreen[2].getColorInfo(), ColorInfo({None, Red, Red, None}));
    EXPECT_EQ(ConstScreen[3].getColorInfo(), ColorInfo(4, None));
  }
}

} // namespace
