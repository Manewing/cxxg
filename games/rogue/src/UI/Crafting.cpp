#include <algorithm>
#include <cxxg/Screen.h>
#include <iomanip>
#include <rogue/Components/Items.h>
#include <rogue/Components/Player.h>
#include <rogue/CraftingDatabase.h>
#include <rogue/CraftingHandler.h>
#include <rogue/Event.h>
#include <rogue/InventoryHandler.h>
#include <rogue/ItemDatabase.h>
#include <rogue/UI/Controller.h>
#include <rogue/UI/Controls.h>
#include <rogue/UI/Crafting.h>
#include <rogue/UI/Frame.h>
#include <rogue/UI/Item.h>
#include <rogue/UI/ListSelect.h>
#include <rogue/UI/Tooltip.h>
#include <rogue/UI/WordWrap.h>
#include <sstream>

namespace rogue::ui {

namespace {

// Layout, positions are relative to the window
constexpr cxxg::types::Size WindowSize = {80, 20};
constexpr int TabRow = 1;
constexpr int HeaderRow = 2;
constexpr int FirstRow = 3;
constexpr int LastRow = 16;
constexpr int FooterSepRow = 17;
constexpr int FooterRow = 18;
constexpr unsigned NumRows = LastRow - FirstRow + 1;

constexpr unsigned ListWidth = 22;
constexpr int Sep1X = ListWidth + 1;
constexpr unsigned MidWidth = 28;
constexpr int MidX = Sep1X + 1;
constexpr int Sep2X = Sep1X + MidWidth + 1;
constexpr int ResX = Sep2X + 1;
constexpr unsigned ResWidth = WindowSize.X - ResX - 1;

constexpr cxxg::types::Size TooltipSize = {40, 10};
constexpr cxxg::types::Position TooltipOffset = {4, 4};

constexpr auto CanCraftColor = cxxg::types::RgbColor{40, 130, 40};
constexpr auto CanNotCraftColor = cxxg::types::RgbColor{200, 80, 55};
constexpr auto HeaderColor = cxxg::types::RgbColor{140, 130, 72};
constexpr auto FocusColor = cxxg::types::RgbColor{230, 200, 90};
constexpr auto DimColor = cxxg::types::RgbColor{110, 110, 110};
constexpr auto NoColor = cxxg::types::Color::NONE;

constexpr std::array<const char *, CraftingController::NumTabs> TabNames = {
    "Forge", "Refine", "Imbue", "Salvage"};

/// Recipes for crafting materials are refined, everything else is forged
bool isRefineRecipe(const CraftingRecipe &Recipe, const ItemDatabase &ItemDb) {
  const auto &Results = Recipe.getResultItems();
  return !Results.empty() &&
         (ItemDb.getItemProto(Results.front()).Type & ItemType::Crafting);
}

std::string getStackName(const Item &It) {
  std::stringstream SS;
  SS << It.getName();
  if (It.StackSize > 1) {
    SS << " x" << It.StackSize;
  }
  return SS.str();
}

/// Formats "<name>   <count>" to fill \p Width
std::string formatCountLine(const std::string &Name, const std::string &Count,
                            unsigned Width) {
  std::stringstream SS;
  const int NameWidth = static_cast<int>(Width) - 8;
  SS << " " << std::left << std::setw(NameWidth)
     << Name.substr(0, std::max(NameWidth, 0)) << std::right << std::setw(6)
     << Count;
  return SS.str();
}

/// Groups equal ids, keeping the order of their first occurrence
std::vector<std::pair<ItemProtoId, unsigned>>
groupIds(const std::vector<ItemProtoId> &Ids) {
  std::vector<std::pair<ItemProtoId, unsigned>> Groups;
  for (const auto &Id : Ids) {
    auto It = std::find_if(Groups.begin(), Groups.end(),
                           [&Id](const auto &G) { return G.first == Id; });
    if (It != Groups.end()) {
      It->second++;
    } else {
      Groups.push_back({Id, 1});
    }
  }
  return Groups;
}

} // namespace

CraftingController::CraftingController(Controller &Ctrl, entt::entity Entity,
                                       entt::registry &Reg,
                                       const CraftingDatabase &CraftingDb,
                                       const CraftingHandler &Crafter)
    : BaseRectDecorator({2, 2}, WindowSize, nullptr), Ctrl(Ctrl),
      Entity(Entity), Reg(Reg), CraftingDb(CraftingDb), Crafter(Crafter) {
  List = std::make_shared<ListSelect>(
      Pos, cxxg::types::Size{ListWidth + 2, NumRows + 2});
  // Keep the last row of the middle column free for the status
  MaterialList = std::make_shared<ListSelect>(
      Pos, cxxg::types::Size{MidWidth + 2, NumRows + 1});
  Comp = List;
  updateElements();
}

bool CraftingController::handleInput(int Char) {
  if (Char >= '1' && Char < '1' + static_cast<int>(NumTabs)) {
    selectTab(static_cast<Tab>(Char - '1'));
    return true;
  }

  switch (Char) {
  case Controls::CloseWindow.Char:
    return false;
  case Controls::Info.Char:
    handleShowInfo();
    return true;
  default:
    break;
  }

  switch (CurrentTab) {
  case Tab::Forge:
  case Tab::Refine:
    if (Char == Controls::Craft.Char) {
      handleCraft(/*CraftAll=*/false);
    } else if (Char == Controls::CraftAll.Char) {
      handleCraft(/*CraftAll=*/true);
    } else {
      List->handleInput(Char);
    }
    break;

  case Tab::Imbue:
    if (Char == Controls::MoveLeft.Char || Char == Controls::MoveRight.Char) {
      MaterialFocus = !MaterialFocus;
    } else if (Char == Controls::AddMaterial.Char) {
      handleAddMaterial();
    } else if (Char == Controls::RemoveMaterial.Char) {
      handleRemoveMaterial();
    } else if (Char == Controls::Imbue.Char) {
      handleImbue();
    } else if (MaterialFocus) {
      MaterialList->handleInput(Char);
    } else {
      const auto PrevIdx = List->getSelectedElement();
      List->handleInput(Char);
      if (PrevIdx != List->getSelectedElement()) {
        AddedMaterials.clear();
        MaterialList->selectElement(0);
      }
    }
    break;

  case Tab::Salvage:
    if (Char == Controls::Salvage.Char) {
      handleSalvage(/*SalvageAll=*/false);
    } else if (Char == Controls::SalvageAll.Char) {
      handleSalvage(/*SalvageAll=*/true);
    } else {
      List->handleInput(Char);
    }
    break;
  }
  return true;
}

void CraftingController::draw(cxxg::Screen &Scr) const {
  updateElements();

  // Clear the window, the lists draw their own background
  Rect.draw(Scr);
  List->setPos(Pos + cxxg::types::Position{0, HeaderRow});
  List->draw(Scr);
  if (CurrentTab == Tab::Imbue) {
    MaterialList->setPos(Pos + cxxg::types::Position{Sep1X, HeaderRow});
    MaterialList->draw(Scr);
  }

  drawFrame(Scr);

  InventoryHandler InvHandler(Entity, Reg, Crafter);
  switch (CurrentTab) {
  case Tab::Forge:
  case Tab::Refine:
    drawRecipeInfo(Scr, InvHandler);
    break;
  case Tab::Imbue:
    drawImbueInfo(Scr, InvHandler);
    break;
  case Tab::Salvage:
    drawSalvageInfo(Scr, InvHandler);
    break;
  }
}

std::string CraftingController::getInteractMsg() const {
  std::vector<KeyOption> Options;
  switch (CurrentTab) {
  case Tab::Forge:
  case Tab::Refine:
    Options = {Controls::Navigate, Controls::Info, Controls::Craft,
               Controls::CraftAll};
    break;
  case Tab::Imbue:
    Options = {Controls::Navigate,    Controls::SwitchColumn,
               Controls::AddMaterial, Controls::RemoveMaterial,
               Controls::Imbue,       Controls::Info};
    break;
  case Tab::Salvage:
    Options = {Controls::Navigate, Controls::Info, Controls::Salvage,
               Controls::SalvageAll};
    break;
  }
  return KeyOption::getInteractMsg(Options);
}

void CraftingController::selectTab(Tab NewTab) {
  if (NewTab == CurrentTab) {
    return;
  }
  TabSelection.at(static_cast<std::size_t>(CurrentTab)) =
      List->getSelectedElement();
  CurrentTab = NewTab;
  MaterialFocus = false;
  AddedMaterials.clear();
  updateElements();
  List->selectElement(TabSelection.at(static_cast<std::size_t>(CurrentTab)));
  MaterialList->selectElement(0);
}

bool CraftingController::isRecipeTab() const {
  return CurrentTab == Tab::Forge || CurrentTab == Tab::Refine;
}

const CraftingRecipe *CraftingController::getSelectedRecipe() const {
  if (!isRecipeTab()) {
    return nullptr;
  }
  const auto SelIdx = List->getSelectedElement();
  if (SelIdx >= RecipeIds.size()) {
    return nullptr;
  }
  return &CraftingDb.getRecipe(RecipeIds.at(SelIdx));
}

bool CraftingController::isSelectedRecipeKnown() const {
  return List->getSelectedElement() < NumKnownRecipes;
}

void CraftingController::handleCraft(bool CraftAll) {
  const auto *Recipe = getSelectedRecipe();
  if (!Recipe) {
    return;
  }
  if (!isSelectedRecipeKnown()) {
    Ctrl.publish(PlayerInfoMessageEvent()
                 << "You do not know this recipe yet, a book of crafting "
                    "can teach it.");
    return;
  }

  InventoryHandler InvHandler(Entity, Reg, Crafter);
  if (!InvHandler.canCraft(*Recipe)) {
    Ctrl.publish(PlayerInfoMessageEvent()
                 << "You do not have the required items to craft "
                 << Recipe->getName() << ".");
    return;
  }

  unsigned Count = 0;
  do {
    if (!InvHandler.tryCraft(*Recipe)) {
      Ctrl.publish(ErrorMessageEvent() << "Unexpectedly failed to craft "
                                       << Recipe->getName() << ".");
      break;
    }
    Count++;
  } while (CraftAll && InvHandler.canCraft(*Recipe));

  if (Count == 0) {
    return;
  }
  PlayerInfoMessageEvent Msg;
  Msg << "You crafted ";
  if (Count > 1) {
    Msg << Count << "x ";
  }
  Msg << Recipe->getName() << ".";
  Ctrl.publish(Msg);
}

std::optional<std::size_t> CraftingController::getSelectedItemIdx() const {
  const auto SelIdx = List->getSelectedElement();
  if (isRecipeTab() || SelIdx >= ItemIndices.size()) {
    return std::nullopt;
  }
  return ItemIndices.at(SelIdx);
}

std::optional<std::size_t> CraftingController::getSelectedMaterialIdx() const {
  const auto SelIdx = MaterialList->getSelectedElement();
  if (CurrentTab != Tab::Imbue || SelIdx >= MaterialIndices.size()) {
    return std::nullopt;
  }
  return MaterialIndices.at(SelIdx);
}

void CraftingController::handleAddMaterial() {
  const auto ItemIdx = getSelectedItemIdx();
  const auto MaterialIdx = getSelectedMaterialIdx();
  if (!ItemIdx || !MaterialIdx) {
    return;
  }

  const auto &Inv = Reg.get<InventoryComp>(Entity).Inv;
  const auto &Material = Inv.getItem(*MaterialIdx);
  AddedMaterials.push_back(ItemProtoId(Material.getId()));

  // Checks both the available amount and if the material can be added
  InventoryHandler InvHandler(Entity, Reg, Crafter);
  if (!InvHandler.previewEnhanceItem(*ItemIdx, AddedMaterials)) {
    AddedMaterials.pop_back();
    Ctrl.publish(PlayerInfoMessageEvent()
                 << "You have no more " << Material.getName() << ".");
  }
}

void CraftingController::handleRemoveMaterial() {
  if (!AddedMaterials.empty()) {
    AddedMaterials.pop_back();
  }
}

void CraftingController::handleImbue() {
  const auto ItemIdx = getSelectedItemIdx();
  if (!ItemIdx) {
    return;
  }
  if (AddedMaterials.empty()) {
    Ctrl.publish(PlayerInfoMessageEvent()
                 << "Add materials to imbue the item with first.");
    return;
  }

  InventoryHandler InvHandler(Entity, Reg, Crafter);
  InvHandler.setEventHub(Ctrl.getEventHub());
  if (!InvHandler.tryEnhanceItem(*ItemIdx, AddedMaterials)) {
    Ctrl.publish(ErrorMessageEvent() << "Unexpectedly failed to imbue item.");
    return;
  }
  AddedMaterials.clear();
  MaterialFocus = false;

  // The imbued item is added last, select it so it can be imbued further
  updateElements();
  const auto &Inv = Reg.get<InventoryComp>(Entity).Inv;
  auto It = std::find(ItemIndices.begin(), ItemIndices.end(), Inv.size() - 1);
  if (It != ItemIndices.end()) {
    List->selectElement(std::distance(ItemIndices.begin(), It));
  }
  MaterialList->selectElement(0);
}

void CraftingController::handleSalvage(bool SalvageAll) {
  const auto ItemIdx = getSelectedItemIdx();
  if (!ItemIdx) {
    return;
  }

  const auto &Inv = Reg.get<InventoryComp>(Entity).Inv;
  const auto It = Inv.getItem(*ItemIdx);
  const auto Results = InventoryHandler::getDismantleResults(It);
  const unsigned Count = SalvageAll ? It.StackSize : 1;

  // Dismantling one item takes it from the stack, keep the index unless the
  // stack is gone
  InventoryHandler InvHandler(Entity, Reg, Crafter);
  unsigned Dismantled = 0;
  for (; Dismantled < Count; Dismantled++) {
    if (!InvHandler.tryDismantleItem(*ItemIdx)) {
      break;
    }
  }
  if (Dismantled == 0) {
    Ctrl.publish(PlayerInfoMessageEvent()
                 << "You can not salvage " << It.getName() << ".");
    return;
  }

  PlayerInfoMessageEvent Msg;
  Msg << "You salvaged ";
  if (Dismantled > 1) {
    Msg << Dismantled << "x ";
  }
  Msg << It.getName() << " into ";
  const char *Sep = "";
  for (const auto &Result : Results) {
    Msg << Sep << Result.Amount * Dismantled << "x " << Result.Name;
    Sep = ", ";
  }
  Msg << ".";
  Ctrl.publish(Msg);
}

void CraftingController::handleShowInfo() {
  const auto &ItemDb = Crafter.getItemDbOrFail();
  std::optional<Item> It;

  if (isRecipeTab()) {
    // Show the plain prototype, crafted items roll their specialization when
    // they are created
    const auto *Recipe = getSelectedRecipe();
    if (Recipe && isSelectedRecipeKnown() &&
        !Recipe->getResultItems().empty()) {
      It = Item(ItemDb.getItemProto(Recipe->getResultItems().front()));
    }
  } else if (auto ItemIdx = getSelectedItemIdx()) {
    InventoryHandler InvHandler(Entity, Reg, Crafter);
    if (CurrentTab == Tab::Imbue && !AddedMaterials.empty()) {
      It = InvHandler.previewEnhanceItem(*ItemIdx, AddedMaterials);
    }
    if (CurrentTab == Tab::Imbue && MaterialFocus) {
      if (auto MaterialIdx = getSelectedMaterialIdx()) {
        It = Reg.get<InventoryComp>(Entity).Inv.getItem(*MaterialIdx);
      }
    }
    if (!It) {
      It = Reg.get<InventoryComp>(Entity).Inv.getItem(*ItemIdx);
    }
  }

  if (It) {
    Ctrl.addWindow(std::make_shared<ItemTooltip>(Pos + TooltipOffset,
                                                 TooltipSize, *It,
                                                 /*Equipped=*/false));
  }
}

void CraftingController::updateElements() const {
  InventoryHandler InvHandler(Entity, Reg, Crafter);
  if (isRecipeTab()) {
    updateRecipeElements(InvHandler);
  } else {
    updateItemElements(InvHandler);
  }
}

void CraftingController::updateRecipeElements(
    InventoryHandler &InvHandler) const {
  const auto *PC = Reg.try_get<PlayerComp>(Entity);
  if (!PC) {
    Ctrl.publish(ErrorMessageEvent()
                 << "Failed to get PlayerComp for crafting controller.");
    return;
  }
  const auto &ItemDb = Crafter.getItemDbOrFail();
  const bool Refine = CurrentTab == Tab::Refine;

  // Known recipes sorted by name, followed by the unknown ones. The order must
  // not depend on the inventory so the selection stays in place while crafting
  RecipeIds.clear();
  std::vector<CraftingRecipeId> UnknownIds;
  for (const auto &[Id, Recipe] : CraftingDb.getRecipes()) {
    if (isRefineRecipe(Recipe, ItemDb) != Refine) {
      continue;
    }
    if (PC->KnownRecipes.count(Id)) {
      RecipeIds.push_back(Id);
    } else {
      UnknownIds.push_back(Id);
    }
  }
  const auto ByName = [this](auto Lhs, auto Rhs) {
    return CraftingDb.getRecipe(Lhs).getName() <
           CraftingDb.getRecipe(Rhs).getName();
  };
  std::sort(RecipeIds.begin(), RecipeIds.end(), ByName);
  std::sort(UnknownIds.begin(), UnknownIds.end(), ByName);
  NumKnownRecipes = RecipeIds.size();
  RecipeIds.insert(RecipeIds.end(), UnknownIds.begin(), UnknownIds.end());

  std::vector<ListSelect::Element> Elements;
  Elements.reserve(RecipeIds.size());
  for (std::size_t Idx = 0; Idx < RecipeIds.size(); ++Idx) {
    const auto &Recipe = CraftingDb.getRecipe(RecipeIds.at(Idx));
    std::stringstream SS;
    if (Idx >= NumKnownRecipes) {
      SS << "??? (";
      if (!Recipe.getResultItems().empty()) {
        SS << ItemDb.getItemProto(Recipe.getResultItems().front()).Type;
      }
      SS << ")";
      Elements.push_back({SS.str(), DimColor});
      continue;
    }
    const auto MaxCount = InvHandler.getMaxCraftCount(Recipe);
    SS << Recipe.getName();
    if (MaxCount > 0) {
      SS << " (" << MaxCount << ")";
    }
    Elements.push_back(
        {SS.str(), MaxCount > 0 ? CanCraftColor : CanNotCraftColor});
  }
  auto PrevIdx = List->getSelectedElement();
  List->setElements(Elements);
  List->selectElement(PrevIdx);
}

void CraftingController::updateItemElements(
    InventoryHandler &InvHandler) const {
  const auto *IC = Reg.try_get<InventoryComp>(Entity);
  if (!IC) {
    ItemIndices.clear();
    MaterialIndices.clear();
    List->setElements({});
    MaterialList->setElements({});
    return;
  }
  const auto &Inv = IC->Inv;

  ItemIndices = CurrentTab == Tab::Imbue ? InvHandler.getEnhanceableItems()
                                         : InvHandler.getDismantleableItems();
  std::vector<ListSelect::Element> Elements;
  for (const auto Idx : ItemIndices) {
    const auto &It = Inv.getItem(Idx);
    Elements.push_back({getStackName(It), getColorForItem(It)});
  }
  auto PrevIdx = List->getSelectedElement();
  List->setElements(Elements);
  List->selectElement(PrevIdx);

  if (CurrentTab != Tab::Imbue) {
    return;
  }

  // Materials that change the selected item, one entry per kind
  MaterialIndices.clear();
  std::vector<ListSelect::Element> MaterialElements;
  if (auto ItemIdx = getSelectedItemIdx()) {
    const auto BaseId = Inv.getItem(*ItemIdx).getId();
    for (const auto Idx : InvHandler.getEnhancementsFor(*ItemIdx)) {
      const auto &It = Inv.getItem(Idx);
      const bool Seen = std::any_of(
          MaterialIndices.begin(), MaterialIndices.end(),
          [&](auto Other) { return Inv.getItem(Other).getId() == It.getId(); });
      if (Seen) {
        continue;
      }
      MaterialIndices.push_back(Idx);

      auto Available = Inv.getItemCount(It.getId());
      if (It.getId() == BaseId && Available > 0) {
        Available--;
      }
      const auto Added =
          std::count(AddedMaterials.begin(), AddedMaterials.end(), It.getId());
      std::stringstream Count;
      if (Added > 0) {
        Count << Added << "/";
      }
      Count << Available;
      MaterialElements.push_back(
          {formatCountLine(It.getName(), Count.str(), MidWidth - 1),
           getColorForItem(It)});
    }
  }
  auto PrevMaterialIdx = MaterialList->getSelectedElement();
  MaterialList->setElements(MaterialElements);
  MaterialList->selectElement(PrevMaterialIdx);
}

void CraftingController::drawFrame(cxxg::Screen &Scr) const {
  const auto Size = getSize();
  const auto At = [this](int X, int Y) {
    return cxxg::types::Position{Pos.X + X, Pos.Y + Y};
  };

  // Outer frame
  Frame::drawFrameHeader(Scr, Pos, "Work Bench", Size.X, NoColor, NoColor);
  for (int Row = 1; Row < static_cast<int>(Size.Y) - 1; Row++) {
    Frame::drawFrameVLine(Scr, At(0, Row), Size.X, NoColor);
  }
  Frame::drawFrameHLine(Scr, At(0, Size.Y - 1), Size.X, NoColor);

  // Tabs, the active one in brackets
  {
    auto P = At(2, TabRow);
    for (std::size_t Idx = 0; Idx < NumTabs; ++Idx) {
      const bool Active = Idx == static_cast<std::size_t>(CurrentTab);
      const std::string Name = TabNames.at(Idx);
      if (Active) {
        Scr[P.Y][P.X] << "[" << FocusColor << Name << NoColor << "]";
      } else {
        Scr[P.Y][P.X + 1] << Name;
      }
      P.X += static_cast<int>(Name.size()) + 4;
    }
  }

  // Column separators and headers
  Frame::drawFrameHLine(Scr, At(0, HeaderRow), Size.X, NoColor);
  Frame::drawFrameHLine(Scr, At(0, FooterSepRow), Size.X, NoColor);
  for (int Row = HeaderRow; Row <= FooterSepRow; Row++) {
    const char C = (Row == HeaderRow || Row == FooterSepRow) ? '+' : '|';
    Scr[Pos.Y + Row][Pos.X + Sep1X] = C;
    Scr[Pos.Y + Row][Pos.X + Sep2X] = C;
  }

  std::array<const char *, 3> Headers = {"Recipes", "Ingredients", "Result"};
  if (CurrentTab == Tab::Imbue) {
    Headers = {"Items", "Materials", "Result"};
  } else if (CurrentTab == Tab::Salvage) {
    Headers = {"Items", "You get", "Item"};
  }
  const std::array<int, 3> HeaderXs = {2, Sep1X + 2, Sep2X + 2};
  for (std::size_t Idx = 0; Idx < Headers.size(); ++Idx) {
    bool Focused = false;
    if (CurrentTab == Tab::Imbue) {
      Focused = (Idx == 0 && !MaterialFocus) || (Idx == 1 && MaterialFocus);
    }
    Scr[Pos.Y + HeaderRow][Pos.X + HeaderXs.at(Idx)]
        << "[" << (Focused ? FocusColor : HeaderColor) << Headers.at(Idx)
        << NoColor << "]";
  }

  // Footer with the key hints
  const char *Footer = "";
  switch (CurrentTab) {
  case Tab::Forge:
  case Tab::Refine:
    Footer = "[^v] recipe  [x] craft  [A] craft all  [q] info  [1-4] tab  "
             "[Esc] close";
    break;
  case Tab::Imbue:
    Footer = "[^v] select  [<>] column  [e] add  [d] undo  [x] imbue  "
             "[q] info  [1-4] tab";
    break;
  case Tab::Salvage:
    Footer = "[^v] item  [x] salvage  [A] salvage stack  [q] info  "
             "[1-4] tab  [Esc] close";
    break;
  }
  Scr[Pos.Y + FooterRow][Pos.X + 2] << DimColor << cxxg::RWidth(Size.X - 4)
                                    << Footer << NoColor;
}

int CraftingController::drawItem(cxxg::Screen &Scr, const Item &It, int Row,
                                 int Last) const {
  const int X = Pos.X + ResX;
  if (Row <= Last) {
    Scr[Pos.Y + Row++][X + 1] << getColorForItem(It)
                              << cxxg::RWidth(ResWidth - 1) << It.getName()
                              << NoColor;
  }
  WordWrap Wrap(getItemText(It), ResWidth - 2);
  for (std::size_t Line = 0; Line < Wrap.getNumLines() && Row <= Last; Line++) {
    Scr[Pos.Y + Row++][X + 2] << Wrap.getLine(Line);
  }
  return Row;
}

void CraftingController::drawRecipeInfo(cxxg::Screen &Scr,
                                        InventoryHandler &InvHandler) const {
  const int MX = Pos.X + MidX;
  const int RX = Pos.X + ResX;
  const auto *Recipe = getSelectedRecipe();
  if (!Recipe) {
    Scr[Pos.Y + FirstRow][MX + 1] << DimColor << "No recipes" << NoColor;
    return;
  }

  const auto &ItemDb = Crafter.getItemDbOrFail();
  if (!isSelectedRecipeKnown()) {
    WordWrap Wrap("You do not know this recipe yet. Books of crafting teach "
                  "new recipes.",
                  MidWidth - 2);
    int Row = FirstRow;
    for (std::size_t Line = 0; Line < Wrap.getNumLines(); Line++) {
      Scr[Pos.Y + Row++][MX + 1] << DimColor << Wrap.getLine(Line) << NoColor;
    }
    if (!Recipe->getResultItems().empty()) {
      Scr[Pos.Y + FirstRow][RX + 1]
          << DimColor << cxxg::RWidth(ResWidth - 1) << "??? ("
          << ItemDb.getItemProto(Recipe->getResultItems().front()).Type << ")"
          << NoColor;
    }
    return;
  }

  // Ingredients with the amount available in the inventory and needed
  int Row = FirstRow;
  for (const auto &Info : InvHandler.getIngredients(*Recipe)) {
    if (Row >= LastRow) {
      break;
    }
    std::stringstream Count;
    Count << Info.Available << "/" << Info.Required;
    Scr[Pos.Y + Row++][MX] << (Info.isAvailable() ? CanCraftColor
                                                  : CanNotCraftColor)
                           << cxxg::RWidth(MidWidth)
                           << formatCountLine(ItemDb.getItemProto(Info.Id).Name,
                                              Count.str(), MidWidth)
                           << NoColor;
  }

  const auto MaxCount = InvHandler.getMaxCraftCount(*Recipe);
  if (MaxCount > 0) {
    Scr[Pos.Y + LastRow][MX + 1] << CanCraftColor << "Can craft " << MaxCount
                                 << "x" << NoColor;
  } else {
    Scr[Pos.Y + LastRow][MX + 1] << CanNotCraftColor << "Missing ingredients"
                                 << NoColor;
  }

  // Results, followed by the item text of the first one
  Row = FirstRow;
  const auto Results = groupIds(Recipe->getResultItems());
  for (const auto &[ItId, Count] : Results) {
    if (Row > LastRow) {
      break;
    }
    const Item It(ItemDb.getItemProto(ItId));
    std::stringstream Name;
    if (Count > 1) {
      Name << Count << "x ";
    }
    Name << It.getName();
    Scr[Pos.Y + Row++][RX + 1] << getColorForItem(It)
                               << cxxg::RWidth(ResWidth - 1) << Name.str()
                               << NoColor;
    if (ItemDb.getItemSpec(ItId) && Row <= LastRow) {
      Scr[Pos.Y + Row++][RX + 2] << DimColor << "+ random bonus" << NoColor;
    }
  }
  if (!Results.empty()) {
    const Item It(ItemDb.getItemProto(Results.front().first));
    WordWrap Wrap(getItemText(It), ResWidth - 2);
    for (std::size_t Line = 0; Line < Wrap.getNumLines() && Row <= LastRow;
         Line++) {
      Scr[Pos.Y + Row++][RX + 2] << Wrap.getLine(Line);
    }
  }
}

void CraftingController::drawImbueInfo(cxxg::Screen &Scr,
                                       InventoryHandler &InvHandler) const {
  const int MX = Pos.X + MidX;
  const int RX = Pos.X + ResX;
  const auto ItemIdx = getSelectedItemIdx();
  if (!ItemIdx) {
    Scr[Pos.Y + FirstRow][Pos.X + 2] << DimColor << "Nothing to imbue"
                                     << NoColor;
    return;
  }

  if (MaterialIndices.empty()) {
    Scr[Pos.Y + FirstRow][MX + 1] << DimColor << "No matching materials"
                                  << NoColor;
  }
  if (!MaterialFocus) {
    Scr[Pos.Y + LastRow][MX + 1] << DimColor << "[>] choose materials"
                                 << NoColor;
  } else {
    Scr[Pos.Y + LastRow][MX + 1] << DimColor << "[e] add  [d] undo" << NoColor;
  }

  const auto &Inv = Reg.get<InventoryComp>(Entity).Inv;
  if (AddedMaterials.empty()) {
    // Show the item as it is now
    drawItem(Scr, Inv.getItem(*ItemIdx), FirstRow, LastRow);
    return;
  }

  // Added materials in order, then the preview of the imbued item
  const auto &ItemDb = Crafter.getItemDbOrFail();
  int Row = FirstRow;
  for (const auto &Id : AddedMaterials) {
    if (Row > LastRow) {
      break;
    }
    Scr[Pos.Y + Row++][RX + 1] << CanCraftColor << cxxg::RWidth(ResWidth - 1)
                               << "+ " << ItemDb.getItemProto(Id).Name
                               << NoColor;
  }
  auto Preview = InvHandler.previewEnhanceItem(*ItemIdx, AddedMaterials);
  if (!Preview) {
    if (Row <= LastRow) {
      Scr[Pos.Y + Row][RX + 1] << CanNotCraftColor << "Can not be combined"
                               << NoColor;
    }
    return;
  }
  if (Row <= LastRow) {
    Scr[Pos.Y + Row++][RX + 1] << HeaderColor << "Becomes:" << NoColor;
  }
  drawItem(Scr, *Preview, Row, LastRow);
}

void CraftingController::drawSalvageInfo(cxxg::Screen &Scr,
                                         InventoryHandler &InvHandler) const {
  (void)InvHandler;
  const int MX = Pos.X + MidX;
  const auto ItemIdx = getSelectedItemIdx();
  if (!ItemIdx) {
    Scr[Pos.Y + FirstRow][Pos.X + 2] << DimColor << "Nothing to salvage"
                                     << NoColor;
    return;
  }

  const auto &It = Reg.get<InventoryComp>(Entity).Inv.getItem(*ItemIdx);
  int Row = FirstRow;
  for (const auto &Result : InventoryHandler::getDismantleResults(It)) {
    if (Row >= LastRow) {
      break;
    }
    std::stringstream Count;
    Count << Result.Amount << "x";
    Scr[Pos.Y + Row++][MX] << CanCraftColor << cxxg::RWidth(MidWidth)
                           << formatCountLine(Result.Name, Count.str(),
                                              MidWidth)
                           << NoColor;
  }
  Scr[Pos.Y + LastRow][MX + 1] << DimColor << "per item, " << It.StackSize
                               << " in stack" << NoColor;

  drawItem(Scr, It, FirstRow, LastRow);
}

} // namespace rogue::ui
