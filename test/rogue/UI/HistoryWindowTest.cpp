#include <cxxg/Screen.h>
#include <gtest/gtest.h>
#include <rogue/History.h>
#include <rogue/UI/History.h>
#include <rogue/UI/Theme.h>
#include <sstream>
#include <utility>

namespace {

TEST(HistoryWindowTest, DrawsMessagesInTheColorsOfTheirTags) {
  rogue::History Hist;
  Hist.add("{name}Rat{/} dealt {damage}5 damage{/}");
  Hist.add("{name}Rat{/} dealt {damage}5 damage{/}");
  Hist.add("Resting...");

  std::stringstream Out;
  cxxg::Screen Scr({80, 24}, Out, /*SetupTerminal=*/false);
  rogue::ui::HistoryController Wdw({0, 0}, Hist);
  Wdw.draw(Scr);

  // Row 0 is the frame header, a repeated message shows its count
  const auto &Th = rogue::ui::Theme::getDefault();
  const auto &First = std::as_const(Scr)[1];
  EXPECT_EQ(First.getBuffer().substr(0, 23), "2x Rat dealt 5 damage  ");
  EXPECT_EQ(First.getColorInfo().at(3), Th.Name);
  EXPECT_EQ(First.getColorInfo().at(6),
            cxxg::types::TermColor(cxxg::types::Color::NONE));
  EXPECT_EQ(First.getColorInfo().at(13), Th.Damage);
  EXPECT_EQ(std::as_const(Scr)[2].getBuffer().substr(0, 11), "Resting... ");
}

} // namespace
