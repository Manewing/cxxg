#include "ItemsCommon.h"
#include <gtest/gtest.h>
#include <rogue/Item.h>
#include <rogue/ItemPrototype.h>
#include <rogue/TextMarkup.h>

namespace {

using PId = rogue::ItemProtoId;

auto DummyEffComp0 =
    rogue::test::DummyComponentEffect<rogue::test::DummyComp<0>>::get();
auto DummyEffComp1 =
    rogue::test::DummyComponentEffect<rogue::test::DummyComp<1>>::get();

auto DummyEffCompReq0 =
    rogue::test::DummyComponentEffect<rogue::test::DummyComp<0>,
                                      rogue::test::DummyRequiredComp<0>>::get();
auto DummyEffCompReq1 =
    rogue::test::DummyComponentEffect<rogue::test::DummyComp<1>,
                                      rogue::test::DummyRequiredComp<1>>::get();

class ItemTest : public ::testing::Test {
public:
  void SetUp() override {
    Reg = entt::registry();
    Entity = Reg.create();
  }

  entt::registry Reg;
  entt::entity Entity;
};

TEST_F(ItemTest, Properties) {
  rogue::ItemPrototype Proto(PId(1), "Test Item", "Test Description",
                             rogue::ItemType::Ring, 1, {});
  rogue::Item Item(Proto);

  EXPECT_EQ(Item.getId(), 1);
  EXPECT_EQ(Item.getName(), "Test Item");
  EXPECT_EQ(Item.getDescription(), "Test Description");
  EXPECT_EQ(Item.getType(), rogue::ItemType::Ring);
  EXPECT_EQ(Item.getMaxStackSize(), 1);
  EXPECT_EQ(Item.getAllEffects().size(), 0);
  EXPECT_EQ(Item.getCapabilityFlags(), rogue::CapabilityFlags::None);
  EXPECT_FALSE(Item.hasEffect(rogue::CapabilityFlags::UseOn, true));
}

TEST_F(ItemTest, HasEffect) {
  auto Proto = rogue::ItemPrototype(
      PId(1), "Test Item", "Test Description",
      rogue::ItemType::Ring | rogue::ItemType::Consumable, 1,
      {{{rogue::CapabilityFlags::Skill | rogue::CapabilityFlags::Self},
        DummyEffComp0}});
  auto Item = rogue::Item(Proto);

  EXPECT_TRUE(Item.hasEffect(rogue::CapabilityFlags::Skill));
  EXPECT_TRUE(Item.hasEffect(rogue::CapabilityFlags::Skill |
                             rogue::CapabilityFlags::Self));
  EXPECT_FALSE(Item.hasEffect(rogue::CapabilityFlags::Skill |
                              rogue::CapabilityFlags::Adjacent));

  Proto = rogue::ItemPrototype(
      PId(1), "Test Item", "Test Description",
      rogue::ItemType::Ring | rogue::ItemType::Consumable, 1,
      {{{rogue::CapabilityFlags::Skill | rogue::CapabilityFlags::Self},
        DummyEffComp0},
       {{rogue::CapabilityFlags::Skill | rogue::CapabilityFlags::Adjacent},
        DummyEffComp0}});
  Item = rogue::Item(Proto);

  EXPECT_TRUE(Item.hasEffect(rogue::CapabilityFlags::Skill));
  EXPECT_TRUE(Item.hasEffect(rogue::CapabilityFlags::Skill |
                             rogue::CapabilityFlags::Self));
  EXPECT_TRUE(Item.hasEffect(rogue::CapabilityFlags::Skill |
                             rogue::CapabilityFlags::Adjacent));
  EXPECT_FALSE(Item.hasEffect(rogue::CapabilityFlags::Skill |
                              rogue::CapabilityFlags::Ranged));
}

TEST_F(ItemTest, Specialization) {
  rogue::ItemPrototype Proto(
      PId(1), "Test Item", "Test Description", rogue::ItemType::Ring, 1,
      {{{rogue::CapabilityFlags::UseOn}, rogue::test::DummyItems::NullEffect}});
  rogue::ItemPrototype SpecProto(PId(2), "Test Spec Item",
                                 "Test Spec Description", rogue::ItemType::Ring,
                                 1,
                                 {{{rogue::CapabilityFlags::Equipment},
                                   rogue::test::DummyItems::NullEffect}});
  auto Specialization = std::make_shared<rogue::ItemPrototype>(SpecProto);
  rogue::Item Item(Proto, 1, Specialization);

  EXPECT_EQ(Item.getId(), 1);
  EXPECT_EQ(Item.getName(), "Test Item");
  EXPECT_EQ(Item.getDescription(), "Test Description");
  EXPECT_EQ(Item.getType(), rogue::ItemType::Ring);
  EXPECT_EQ(Item.getMaxStackSize(), 1);
  EXPECT_EQ(Item.getAllEffects().size(), 2);
  EXPECT_EQ(Item.getCapabilityFlags(),
            rogue::CapabilityFlags::Equipment | rogue::CapabilityFlags::UseOn);
  EXPECT_TRUE(Item.hasEffect(rogue::CapabilityFlags::Equipment, true));
  EXPECT_TRUE(Item.hasEffect(rogue::CapabilityFlags::UseOn, true));
}

TEST_F(ItemTest, SpecializationOverrides) {
  rogue::ItemPrototype Proto(
      PId(1), "Test Item", "Test Description", rogue::ItemType::Ring, 1,
      {{{rogue::CapabilityFlags::UseOn}, rogue::test::DummyItems::NullEffect}});
  rogue::ItemPrototype SpecProto(PId(2), "Test Spec Item",
                                 "Test Spec Description",
                                 rogue::ItemType::Weapon, 99,
                                 {{{rogue::CapabilityFlags::Equipment},
                                   rogue::test::DummyItems::NullEffect}});
  auto Specialization = std::make_shared<rogue::ItemPrototype>(SpecProto);
  rogue::Item Item(Proto, 1, Specialization, /*SpecOverrides=*/true);

  EXPECT_EQ(Item.getId(), 1);
  EXPECT_EQ(Item.getName(), "Test Spec Item");
  EXPECT_EQ(Item.getDescription(), "Test Spec Description");
  EXPECT_EQ(Item.getType(), rogue::ItemType::Weapon);
  EXPECT_EQ(Item.getMaxStackSize(), 99);
  EXPECT_EQ(Item.getAllEffects().size(), 1);
  EXPECT_EQ(Item.getCapabilityFlags(), rogue::CapabilityFlags::Equipment);
  EXPECT_TRUE(Item.hasEffect(rogue::CapabilityFlags::Equipment, true));
  EXPECT_FALSE(Item.hasEffect(rogue::CapabilityFlags::UseOn, true));
}

TEST_F(ItemTest, CanApplyTo) {
  rogue::ItemPrototype Proto(
      PId(1), "Test Item", "Test Description",
      rogue::ItemType::Ring | rogue::ItemType::Consumable, 1,
      {{{rogue::CapabilityFlags::UseOn}, DummyEffCompReq0}});
  rogue::ItemPrototype SpecProto(
      PId(2), "Test Item", "Test Description", rogue::ItemType::Ring, 1,
      {{{rogue::CapabilityFlags::Equipment}, DummyEffCompReq1}});
  auto Specialization = std::make_shared<rogue::ItemPrototype>(SpecProto);

  rogue::Item Item(Proto);
  EXPECT_FALSE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::UseOn));
  EXPECT_FALSE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment));

  Reg.emplace<rogue::test::DummyRequiredComp<0>>(Entity);
  EXPECT_TRUE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::UseOn));
  EXPECT_FALSE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment));

  Item = rogue::Item(Proto, 1, Specialization);
  EXPECT_TRUE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::UseOn));
  EXPECT_FALSE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment));

  Reg.emplace<rogue::test::DummyRequiredComp<1>>(Entity);
  EXPECT_TRUE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::UseOn));
  EXPECT_TRUE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment));

  Item = rogue::Item(Proto, 1, Specialization, /*SpecOverrides=*/true);
  EXPECT_FALSE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::UseOn));
  EXPECT_TRUE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment));

  Reg.remove<rogue::test::DummyRequiredComp<1>>(Entity);
  EXPECT_FALSE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::UseOn));
  EXPECT_FALSE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment));
}

TEST_F(ItemTest, CanApplyToWithCost) {
  rogue::ItemPrototype Proto(
      PId(1), "Test Item", "Test Description",
      rogue::ItemType::Ring | rogue::ItemType::Consumable, 1,
      {{{rogue::CapabilityFlags::UseOn, 10, 0, 0},
        rogue::test::DummyItems::NullEffect},
       {{rogue::CapabilityFlags::Equipment, 0, 0, 10},
        rogue::test::DummyItems::NullEffect}});
  rogue::ItemPrototype SpecProto(
      PId(2), "Test Item", "Test Description", rogue::ItemType::Ring, 1,
      {{{rogue::CapabilityFlags::Equipment, 0, 0, 10},
        rogue::test::DummyItems::NullEffect}});
  auto Specialization = std::make_shared<rogue::ItemPrototype>(SpecProto);

  auto Item = rogue::Item(Proto, 1, Specialization);
  EXPECT_FALSE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::UseOn));
  EXPECT_FALSE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment));

  Reg.emplace<rogue::AgilityComp>(Entity);
  EXPECT_TRUE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::UseOn));
  EXPECT_FALSE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment));

  auto &HC = Reg.emplace<rogue::HealthComp>(Entity);
  HC.Value = 15;
  EXPECT_TRUE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::UseOn));
  EXPECT_FALSE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment));

  HC.Value = 20;
  EXPECT_TRUE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::UseOn));
  EXPECT_TRUE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment));
}

TEST_F(ItemTest, ApplyToWithSpecialization) {
  rogue::ItemPrototype Proto(
      PId(1), "Test Item", "Test Description", rogue::ItemType::Ring, 1,
      {{{rogue::CapabilityFlags::Equipment}, DummyEffComp0}});
  rogue::ItemPrototype SpecProto(
      PId(2), "Test Item", "Test Description", rogue::ItemType::Ring, 1,
      {{{rogue::CapabilityFlags::Equipment}, DummyEffComp1}});
  auto Specialization = std::make_shared<rogue::ItemPrototype>(SpecProto);

  auto Item = rogue::Item(Proto, 1, Specialization);
  Item.applyTo(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment);

  ASSERT_TRUE(Reg.any_of<rogue::test::DummyComp<0>>(Entity));
  EXPECT_EQ(Reg.get<rogue::test::DummyComp<0>>(Entity).Value, 1);

  ASSERT_TRUE(Reg.any_of<rogue::test::DummyComp<1>>(Entity));
  EXPECT_EQ(Reg.get<rogue::test::DummyComp<1>>(Entity).Value, 1);
}

TEST_F(ItemTest, ApplyToWithSpecializationOverride) {
  rogue::ItemPrototype Proto(
      PId(1), "Test Item", "Test Description", rogue::ItemType::Ring, 1,
      {{{rogue::CapabilityFlags::Equipment}, DummyEffComp0}});
  rogue::ItemPrototype SpecProto(
      PId(2), "Test Item", "Test Description", rogue::ItemType::Ring, 1,
      {{{rogue::CapabilityFlags::Equipment}, DummyEffComp1}});
  auto Specialization = std::make_shared<rogue::ItemPrototype>(SpecProto);

  auto Item = rogue::Item(Proto, 1, Specialization, /*SpecOverrides=*/true);
  Item.applyTo(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment);

  EXPECT_FALSE(Reg.any_of<rogue::test::DummyComp<0>>(Entity));

  ASSERT_TRUE(Reg.any_of<rogue::test::DummyComp<1>>(Entity));
  EXPECT_EQ(Reg.get<rogue::test::DummyComp<1>>(Entity).Value, 1);
}

TEST_F(ItemTest, ApplyToWithSpecMutuallyExclusiveFlags) {
  rogue::ItemPrototype Proto(
      PId(1), "Test Item", "Test Description", rogue::ItemType::Ring, 1,
      {{{rogue::CapabilityFlags::Equipment}, DummyEffComp0}});
  rogue::ItemPrototype SpecProto(
      PId(2), "Test Item", "Test Description", rogue::ItemType::Consumable, 1,
      {{{rogue::CapabilityFlags::UseOn}, DummyEffComp1}});
  auto Specialization = std::make_shared<rogue::ItemPrototype>(SpecProto);

  auto Item = rogue::Item(Proto, 1, Specialization);

  EXPECT_TRUE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment));
  EXPECT_TRUE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::UseOn));

  ASSERT_FALSE(Reg.any_of<rogue::test::DummyComp<0>>(Entity));
  Item.applyTo(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment);
  ASSERT_TRUE(Reg.any_of<rogue::test::DummyComp<0>>(Entity));
  EXPECT_EQ(Reg.get<rogue::test::DummyComp<0>>(Entity).Value, 1);

  ASSERT_FALSE(Reg.any_of<rogue::test::DummyComp<1>>(Entity));
  Item.applyTo(Entity, Entity, Reg, rogue::CapabilityFlags::UseOn);
  ASSERT_TRUE(Reg.any_of<rogue::test::DummyComp<1>>(Entity));
  EXPECT_EQ(Reg.get<rogue::test::DummyComp<1>>(Entity).Value, 1);
}

TEST_F(ItemTest, CanRemoveFrom) {
  rogue::ItemPrototype Proto(
      PId(1), "Test Item", "Test Description",
      rogue::ItemType::Ring | rogue::ItemType::Consumable, 1,
      {{{rogue::CapabilityFlags::UseOn}, DummyEffCompReq0}});
  rogue::ItemPrototype SpecProto(
      PId(2), "Test Item", "Test Description", rogue::ItemType::Ring, 1,
      {{{rogue::CapabilityFlags::Equipment}, DummyEffCompReq1}});
  auto Specialization = std::make_shared<rogue::ItemPrototype>(SpecProto);

  rogue::Item Item(Proto);
  EXPECT_FALSE(
      Item.canRemoveFrom(Entity, Entity, Reg, rogue::CapabilityFlags::UseOn));
  EXPECT_FALSE(Item.canRemoveFrom(Entity, Entity, Reg,
                                  rogue::CapabilityFlags::Equipment));

  Reg.emplace<rogue::test::DummyComp<0>>(Entity);
  Reg.emplace<rogue::test::DummyRequiredComp<0>>(Entity);
  EXPECT_TRUE(
      Item.canRemoveFrom(Entity, Entity, Reg, rogue::CapabilityFlags::UseOn));
  EXPECT_FALSE(Item.canRemoveFrom(Entity, Entity, Reg,
                                  rogue::CapabilityFlags::Equipment));

  Item = rogue::Item(Proto, 1, Specialization);
  EXPECT_TRUE(
      Item.canRemoveFrom(Entity, Entity, Reg, rogue::CapabilityFlags::UseOn));
  EXPECT_FALSE(Item.canRemoveFrom(Entity, Entity, Reg,
                                  rogue::CapabilityFlags::Equipment));

  Reg.emplace<rogue::test::DummyComp<1>>(Entity);
  Reg.emplace<rogue::test::DummyRequiredComp<1>>(Entity);
  EXPECT_TRUE(
      Item.canRemoveFrom(Entity, Entity, Reg, rogue::CapabilityFlags::UseOn));
  EXPECT_TRUE(Item.canRemoveFrom(Entity, Entity, Reg,
                                 rogue::CapabilityFlags::Equipment));

  Item = rogue::Item(Proto, 1, Specialization, /*SpecOverrides=*/true);
  EXPECT_FALSE(
      Item.canRemoveFrom(Entity, Entity, Reg, rogue::CapabilityFlags::UseOn));
  EXPECT_TRUE(Item.canRemoveFrom(Entity, Entity, Reg,
                                 rogue::CapabilityFlags::Equipment));

  Reg.remove<rogue::test::DummyComp<1>>(Entity);
  Reg.remove<rogue::test::DummyRequiredComp<1>>(Entity);
  EXPECT_FALSE(
      Item.canRemoveFrom(Entity, Entity, Reg, rogue::CapabilityFlags::UseOn));
  EXPECT_FALSE(Item.canRemoveFrom(Entity, Entity, Reg,
                                  rogue::CapabilityFlags::Equipment));
}

TEST_F(ItemTest, RemoveFromWithSpecialization) {
  rogue::ItemPrototype Proto(
      PId(1), "Test Item", "Test Description", rogue::ItemType::Ring, 1,
      {{{rogue::CapabilityFlags::Equipment}, DummyEffComp0}});
  rogue::ItemPrototype SpecProto(
      PId(2), "Test Item", "Test Description", rogue::ItemType::Ring, 1,
      {{{rogue::CapabilityFlags::Equipment}, DummyEffComp1}});
  auto Specialization = std::make_shared<rogue::ItemPrototype>(SpecProto);

  auto Item = rogue::Item(Proto, 1, Specialization);
  EXPECT_TRUE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment));
  Item.applyTo(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment);
  Item.removeFrom(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment);

  EXPECT_FALSE(Reg.any_of<rogue::test::DummyComp<0>>(Entity));
  EXPECT_FALSE(Reg.any_of<rogue::test::DummyComp<1>>(Entity));
}

TEST_F(ItemTest, RemoveFromWithSpecializationOverride) {
  rogue::ItemPrototype Proto(
      PId(1), "Test Item", "Test Description", rogue::ItemType::Ring, 1,
      {{{rogue::CapabilityFlags::Equipment}, DummyEffComp0}});
  rogue::ItemPrototype SpecProto(
      PId(2), "Test Item", "Test Description", rogue::ItemType::Ring, 1,
      {{{rogue::CapabilityFlags::Equipment}, DummyEffComp1}});
  auto Specialization = std::make_shared<rogue::ItemPrototype>(SpecProto);

  auto Item = rogue::Item(Proto, 1, Specialization, /*SpecOverrides=*/true);
  EXPECT_TRUE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment));
  Item.applyTo(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment);

  EXPECT_TRUE(Item.canRemoveFrom(Entity, Entity, Reg,
                                 rogue::CapabilityFlags::Equipment));
  Item.removeFrom(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment);

  EXPECT_FALSE(Reg.any_of<rogue::test::DummyComp<0>>(Entity));
  EXPECT_FALSE(Reg.any_of<rogue::test::DummyComp<1>>(Entity));
}

TEST_F(ItemTest, RemoveFromWithSpecMutuallyExclusive) {
  rogue::ItemPrototype Proto(
      PId(1), "Test Item", "Test Description", rogue::ItemType::Ring, 1,
      {{{rogue::CapabilityFlags::Equipment}, DummyEffComp0}});
  rogue::ItemPrototype SpecProto(
      PId(2), "Test Item", "Test Description", rogue::ItemType::Consumable, 1,
      {{{rogue::CapabilityFlags::UseOn}, DummyEffComp1}});
  auto Specialization = std::make_shared<rogue::ItemPrototype>(SpecProto);

  auto Item = rogue::Item(Proto, 1, Specialization);
  EXPECT_TRUE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment));
  Item.applyTo(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment);
  EXPECT_TRUE(
      Item.canApplyTo(Entity, Entity, Reg, rogue::CapabilityFlags::UseOn));
  Item.applyTo(Entity, Entity, Reg, rogue::CapabilityFlags::UseOn);

  EXPECT_TRUE(Reg.any_of<rogue::test::DummyComp<0>>(Entity));
  EXPECT_TRUE(Reg.any_of<rogue::test::DummyComp<1>>(Entity));

  EXPECT_TRUE(Item.canRemoveFrom(Entity, Entity, Reg,
                                 rogue::CapabilityFlags::Equipment));
  Item.removeFrom(Entity, Entity, Reg, rogue::CapabilityFlags::Equipment);

  EXPECT_FALSE(Reg.any_of<rogue::test::DummyComp<0>>(Entity));
  EXPECT_TRUE(
      Item.canRemoveFrom(Entity, Entity, Reg, rogue::CapabilityFlags::UseOn));
  Item.removeFrom(Entity, Entity, Reg, rogue::CapabilityFlags::UseOn);
  EXPECT_FALSE(Reg.any_of<rogue::test::DummyComp<1>>(Entity));
}

/// Returns \p Count different effects with the flags, as many as an item has
/// after crafting merged its materials
std::vector<rogue::EffectInfo> getEffects(unsigned Count,
                                          rogue::CapabilityFlags Flags) {
  using rogue::test::DummyItemEffect;
  const std::shared_ptr<rogue::ItemEffect> Effects[] = {
      std::make_shared<DummyItemEffect<0>>(1),
      std::make_shared<DummyItemEffect<1>>(1),
      std::make_shared<DummyItemEffect<2>>(1),
      std::make_shared<DummyItemEffect<3>>(1),
      std::make_shared<DummyItemEffect<4>>(1),
      std::make_shared<DummyItemEffect<5>>(1),
  };
  std::vector<rogue::EffectInfo> Infos;
  for (unsigned I = 0; I < Count; I++) {
    Infos.push_back({{Flags}, Effects[I]});
  }
  return Infos;
}

TEST(ItemTagTest, TypesHaveTheTagOfTheirColor) {
  using IT = rogue::ItemType;
  using rogue::markup::Tag;
  const std::pair<rogue::ItemType, std::optional<Tag>> Cases[] = {
      {IT::Quest | IT::Crafting, Tag::Quest},
      {IT::Ring, Tag::Equipment},
      {IT::Weapon | IT::Consumable, Tag::Equipment},
      {IT::Consumable, Tag::Consumable},
      {IT::Crafting, Tag::Crafting},
      {IT::CraftingBase, std::nullopt},
  };
  for (const auto &[Type, Expected] : Cases) {
    EXPECT_EQ(rogue::getItemTag(Type), Expected) << Type;
  }
}

TEST(ItemTagTest, EquipmentQualityFollowsTheNumberOfEffects) {
  using rogue::markup::Tag;
  const std::pair<unsigned, Tag> Cases[] = {
      {1, Tag::Equipment}, {2, Tag::Uncommon},  {3, Tag::Rare},
      {4, Tag::Epic},      {5, Tag::Legendary}, {6, Tag::Legendary},
  };
  for (const auto &[Count, Expected] : Cases) {
    const rogue::ItemPrototype Proto(
        PId(0), "ring", "", rogue::ItemType::Ring, 1,
        getEffects(Count, rogue::CapabilityFlags::Equipment));
    EXPECT_EQ(rogue::getItemTag(rogue::Item(Proto)), Expected) << Count;
  }
}

TEST(ItemTagTest, NullEffectsDoNotCount) {
  auto Effects = getEffects(1, rogue::CapabilityFlags::Equipment);
  Effects.push_back({{rogue::CapabilityFlags::Equipment},
                     std::make_shared<rogue::NullEffect>()});
  const rogue::ItemPrototype Proto(PId(0), "ring", "", rogue::ItemType::Ring, 1,
                                   Effects);
  EXPECT_EQ(rogue::getItemTag(rogue::Item(Proto)),
            rogue::markup::Tag::Equipment);
}

TEST(ItemTagTest, ConsumableCraftingBasesCountTheirUseEffects) {
  const auto Type = rogue::ItemType::CraftingBase | rogue::ItemType::Consumable;
  const rogue::ItemPrototype Proto(
      PId(0), "potion", "", Type, 1,
      getEffects(3,
                 rogue::CapabilityFlags::UseOn | rogue::CapabilityFlags::Self));
  EXPECT_EQ(rogue::getItemTag(rogue::Item(Proto)), rogue::markup::Tag::Rare);
}

TEST(ItemTagTest, NameMarkupIsTheEscapedNameInTheTag) {
  const rogue::ItemPrototype Ring(PId(0), "Odd {heal} Ring", "",
                                  rogue::ItemType::Ring, 1, {});
  EXPECT_EQ(rogue::getItemNameMarkup(rogue::Item(Ring)),
            "{equipment}Odd {{heal} Ring{/}");
  const rogue::ItemPrototype Base(PId(1), "Base {x}", "",
                                  rogue::ItemType::CraftingBase, 1, {});
  EXPECT_EQ(rogue::getItemNameMarkup(rogue::Item(Base)), "Base {{x}");
}

} // namespace
