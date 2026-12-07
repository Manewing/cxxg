#include <gtest/gtest.h>
#include <rogue/Components/Buffs.h>
#include <rogue/Components/Visual.h>
#include <rogue/Event.h>
#include <rogue/EventHub.h>
#include <rogue/History.h>

namespace {

using rogue::History;

std::vector<std::pair<std::string, unsigned>> getMessages(const History &Hist) {
  std::vector<std::pair<std::string, unsigned>> Msgs;
  for (const auto &Msg : Hist.getMessages()) {
    Msgs.emplace_back(Msg.Text, Msg.Count);
  }
  return Msgs;
}

TEST(HistoryTest, RepeatedMessagesAreCounted) {
  History Hist;
  Hist.add("a");
  Hist.add("a");
  Hist.add("b");
  Hist.add("a");
  EXPECT_EQ(getMessages(Hist), (std::vector<std::pair<std::string, unsigned>>{
                                   {"a", 2}, {"b", 1}, {"a", 1}}));
}

TEST(HistoryTest, ListenerSeesEveryMessage) {
  std::vector<std::string> Seen;
  History Hist([&Seen](const std::string &Msg) { Seen.push_back(Msg); });
  Hist.add("a");
  Hist.add("a");
  EXPECT_EQ(Seen, (std::vector<std::string>{"a", "a"}));
}

/// Writes the events of a hub into a history. Debug writes the events of all
/// entities, so the tests need no player.
class EventHistoryWriterTest : public ::testing::Test {
protected:
  void SetUp() override { Writer.setEventHub(&Hub); }

  entt::entity createNamed(const std::string &Name) {
    auto Entity = Reg.create();
    Reg.emplace<rogue::NameComp>(Entity, Name, "");
    return Entity;
  }

  std::string getLastMessage() const {
    if (Hist.getMessages().empty()) {
      return "";
    }
    return Hist.getMessages().back().Text;
  }

  entt::registry Reg;
  rogue::EventHub Hub;
  History Hist;
  rogue::EventHistoryWriter Writer{Hist, /*Debug=*/true};
};

TEST_F(EventHistoryWriterTest, AttackTagsNamesAndDamage) {
  rogue::EntityAttackEvent Event;
  Event.Attacker = createNamed("Rat");
  Event.Target = createNamed("Hero");
  Event.Registry = &Reg;
  Event.Damage = 5;
  Hub.publish(Event);
  EXPECT_EQ(getLastMessage(),
            "{name}Rat{/} dealt {damage}5 damage{/} to {name}Hero{/}");

  Event.Damage = std::nullopt;
  Hub.publish(Event);
  EXPECT_EQ(getLastMessage(), "{name}Hero{/} blocked attack of {name}Rat{/}");
}

TEST_F(EventHistoryWriterTest, NamesFromTheDataAreEscaped) {
  rogue::SpawnEntityEvent Event;
  Event.Entity = createNamed("Rat {heal}");
  Event.Registry = &Reg;
  Hub.publish(Event);
  EXPECT_EQ(getLastMessage(), "A {name}Rat {{heal}{/} appeared");
}

TEST_F(EventHistoryWriterTest, CombatBuffsAreDebuffs) {
  rogue::BlindedDebuffComp Blinded;
  rogue::BuffAppliedEvent Event;
  Event.SrcEt = createNamed("Bat");
  Event.TargetEt = createNamed("Hero");
  Event.Registry = &Reg;
  Event.Buff = &Blinded;
  Event.IsCombat = true;
  Hub.publish(Event);
  EXPECT_EQ(getLastMessage(),
            "{name}Bat{/} applied {debuff}Blinded{/} to {name}Hero{/}");

  Event.IsCombat = false;
  Hub.publish(Event);
  EXPECT_EQ(getLastMessage(),
            "{name}Bat{/} applied {buff}Blinded{/} to {name}Hero{/}");
}

TEST_F(EventHistoryWriterTest, ReducingBuffEffectsAreDebuffs) {
  rogue::PoisonDebuffComp Poison;
  Poison.init(0.5, 10.0, 2);
  rogue::BuffApplyEffectEvent Event;
  Event.Entity = createNamed("Hero");
  Event.Registry = &Reg;
  Event.Buff = &Poison;
  Event.IsReduce = true;
  Hub.publish(Event);
  EXPECT_EQ(getLastMessage(),
            "{debuff}Poison damage taken 0.5 HP{/} on {name}Hero{/}");
}

TEST_F(EventHistoryWriterTest, RestoreHealthTagsTheAmount) {
  rogue::RestoreHealthEvent Event;
  Event.Entity = createNamed("Hero");
  Event.Registry = &Reg;
  Event.Amount = 7;
  Event.RestoreSource = "Potion";
  Hub.publish(Event);
  EXPECT_EQ(getLastMessage(), "{name}Hero{/} restored {heal}7 health{/} from "
                              "{name}Potion{/}");
}

TEST_F(EventHistoryWriterTest, ExpiredBuffsAreEffects) {
  rogue::BlindedDebuffComp Blinded;
  rogue::BuffExpiredEvent Event;
  Event.Entity = createNamed("Hero");
  Event.Registry = &Reg;
  Event.Buff = &Blinded;
  Hub.publish(Event);
  EXPECT_EQ(getLastMessage(),
            "Buff {effect}Blinded{/} expired on {name}Hero{/}");
}

TEST_F(EventHistoryWriterTest, PlayerMessagesKeepTheirTags) {
  // Senders tag item names and escape the rest of the data
  Hub.publish(rogue::PlayerInfoMessageEvent()
              << "Crafted {consumable}Potion{/} and {{x}");
  EXPECT_EQ(getLastMessage(), "Crafted {consumable}Potion{/} and {{x}");
}

TEST_F(EventHistoryWriterTest, OtherMessagesArePlainTextInTheirTag) {
  Hub.publish(rogue::WarningMessageEvent() << "Careful {x}");
  EXPECT_EQ(getLastMessage(), "{warning}Warning: Careful {{x}{/}");
  Hub.publish(rogue::ErrorMessageEvent() << "Broken");
  EXPECT_EQ(getLastMessage(), "{error}Error: Broken{/}");
  Hub.publish(rogue::DebugMessageEvent() << "Trace");
  EXPECT_EQ(getLastMessage(), "{debug}Debug: Trace{/}");
}

} // namespace
