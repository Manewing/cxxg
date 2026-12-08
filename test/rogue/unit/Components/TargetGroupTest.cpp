#include <gtest/gtest.h>
#include <rogue/Components/RaceFaction.h>

namespace {

using rogue::FactionKind;
using rogue::TargetGroup;

TEST(TargetGroupTest, NamesOfTheGameData) {
  EXPECT_EQ(rogue::getTargetGroup("self"), TargetGroup::Self);
  EXPECT_EQ(rogue::getTargetGroup("allies"), TargetGroup::Allies);
  EXPECT_EQ(rogue::getTargetGroup("others"), TargetGroup::Others);
}

TEST(TargetGroupTest, UnknownNameThrows) {
  EXPECT_THROW(rogue::getTargetGroup("enemies"), std::runtime_error);
  EXPECT_THROW(rogue::getTargetGroup(""), std::runtime_error);
}

TEST(TargetGroupTest, AllHoldsEveryGroup) {
  EXPECT_EQ(TargetGroup::Self | TargetGroup::Allies | TargetGroup::Others,
            TargetGroup::All);
}

TEST(TargetGroupTest, MaskContainsOnlyItsGroups) {
  const auto Mask = TargetGroup::Self | TargetGroup::Allies;
  EXPECT_TRUE(rogue::contains(Mask, TargetGroup::Self));
  EXPECT_TRUE(rogue::contains(Mask, TargetGroup::Allies));
  EXPECT_FALSE(rogue::contains(Mask, TargetGroup::Others));
  EXPECT_FALSE(rogue::contains(TargetGroup::None, TargetGroup::Self));
}

TEST(TargetGroupTest, GroupOfATargetSeenFromTheSource) {
  entt::registry Reg;
  const auto Source = Reg.create();
  const auto Target = Reg.create();
  const auto Enemy = std::optional<FactionKind>(FactionKind::Enemy);
  const auto Player = std::optional<FactionKind>(FactionKind::Player);
  const std::optional<FactionKind> NoFaction;

  struct Case {
    const char *Name;
    entt::entity Source;
    std::optional<FactionKind> SourceFaction;
    entt::entity Target;
    std::optional<FactionKind> TargetFaction;
    TargetGroup Expected;
  };
  const std::vector<Case> Cases = {
      {"the source itself", Source, Enemy, Source, Enemy, TargetGroup::Self},
      {"itself without a faction", Source, NoFaction, Source, NoFaction,
       TargetGroup::Self},
      {"same faction", Source, Enemy, Target, Enemy, TargetGroup::Allies},
      {"other faction", Source, Enemy, Target, Player, TargetGroup::Others},
      {"target without faction", Source, Enemy, Target, NoFaction,
       TargetGroup::Others},
      {"source without faction", Source, NoFaction, Target, Enemy,
       TargetGroup::Others},
      // Damage that outlives its source or has none, e.g. a trap
      {"no source", entt::null, Enemy, Target, Enemy, TargetGroup::Allies},
      {"no source, no faction", entt::null, NoFaction, Target, Enemy,
       TargetGroup::Others},
  };
  for (const auto &C : Cases) {
    EXPECT_EQ(rogue::getTargetGroup(C.Source, C.SourceFaction, C.Target,
                                    C.TargetFaction),
              C.Expected)
        << C.Name;
  }
}

} // namespace
