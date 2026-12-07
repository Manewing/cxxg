#include <gtest/gtest.h>
#include <rogue/Components/LOS.h>
#include <rogue/Components/Transform.h>
#include <rogue/Components/Visual.h>
#include <rogue/Level.h>
#include <rogue/Renderer.h>

namespace {

using cxxg::types::RgbColor;
using cxxg::types::TermColor;

/// The color of tiles seen before but out of sight, as Game draws them
const TermColor ShadowColor = RgbColor{30, 30, 30, true, 0, 0, 0};

/// A level of one open row. The player at x=1 sees two tiles to each side,
/// x=6 is out of sight.
class RendererTest : public ::testing::Test {
public:
  void SetUp() override {
    const auto Player = Lvl.Reg.create();
    Lvl.Reg.emplace<rogue::PositionComp>(Player, ymir::Point2d<int>{1, 1});
    Lvl.Reg.emplace<rogue::LineOfSightComp>(Player, /*LOSRange=*/2u,
                                            /*MaxLOSRange=*/2u);
    Lvl.Reg.emplace<rogue::VisibleLOSComp>(Player);
  }

  entt::entity createEntity(ymir::Point2d<int> Pos) {
    const auto Entity = Lvl.Reg.create();
    Lvl.Reg.emplace<rogue::PositionComp>(Entity, Pos);
    Lvl.Reg.emplace<rogue::TileComp>(
        Entity, rogue::Tile{{'H', ExitColor}, /*ZIndex=*/0});
    Lvl.Reg.emplace<rogue::VisibleComp>(Entity);
    return Entity;
  }

  /// Updates the level and draws it as Game does, the screen position of a
  /// tile is its level position. The update marks what is in sight as seen.
  cxxg::types::ColoredChar render(ymir::Point2d<int> Pos) {
    Lvl.update(/*IsTick=*/false);
    rogue::Renderer Render({8, 3}, Lvl, /*Center=*/{4, 1});
    Render.renderAllLineOfSight();
    Render.renderEntities();
    Render.renderShadow(/*Darkness=*/30);
    Render.renderFogOfWar(Lvl.getPlayerSeenMap());
    return Render.get().getTile(Pos);
  }

  /// Has a background, so the renderer takes it as it is
  const TermColor ExitColor = RgbColor{1, 2, 3, true, 4, 5, 6};
  rogue::Level Lvl{0, {8, 3}};
};

TEST_F(RendererTest, RememberedEntityOutOfSightStaysInTheShadowColor) {
  const auto Exit = createEntity({6, 1});
  Lvl.Reg.emplace<rogue::RememberedComp>(Exit);
  Lvl.revealMap();
  const auto Tile = render({6, 1});
  EXPECT_EQ(Tile.Char, 'H');
  EXPECT_EQ(Tile.Color, ShadowColor);
}

TEST_F(RendererTest, OtherEntityOutOfSightIsNotDrawn) {
  createEntity({6, 1});
  Lvl.revealMap();
  const auto Tile = render({6, 1});
  EXPECT_EQ(Tile.Char, '.');
  EXPECT_EQ(Tile.Color, ShadowColor);
}

TEST_F(RendererTest, EntityThatBlocksTheLineOfSightStaysLikeARememberedOne) {
  // Trees and closed doors, they also collide
  const auto Tree = createEntity({6, 1});
  Lvl.Reg.emplace<rogue::BlocksLOS>(Tree);
  Lvl.Reg.emplace<rogue::CollisionComp>(Tree);
  Lvl.revealMap();
  const auto Tile = render({6, 1});
  EXPECT_EQ(Tile.Char, 'H');
  EXPECT_EQ(Tile.Color, ShadowColor);
}

TEST_F(RendererTest, RememberedEntityNeverSeenStaysInTheFog) {
  const auto Exit = createEntity({6, 1});
  Lvl.Reg.emplace<rogue::RememberedComp>(Exit);
  EXPECT_EQ(render({6, 1}).Char, '#');
}

TEST_F(RendererTest, RememberedEntityInSightHasItsOwnColor) {
  const auto Exit = createEntity({2, 1});
  Lvl.Reg.emplace<rogue::RememberedComp>(Exit);
  const auto Tile = render({2, 1});
  EXPECT_EQ(Tile.Char, 'H');
  EXPECT_EQ(Tile.Color, ExitColor);
}

} // namespace
