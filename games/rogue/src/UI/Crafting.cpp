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
#include <rogue/ItemPrototype.h>
#include <rogue/TextMarkup.h>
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

std::string getRecipeNameMarkup(const CraftingRecipe &Recipe,
                                const ItemDatabase &ItemDb) {
  for (const auto ResultId : Recipe.getResultItems()) {
    const auto &Proto = ItemDb.getItemProto(ResultId);
    if (Proto.Name != Recipe.getName()) {
      continue;
    }
    if (const auto Tag = getItemTag(Proto.Type)) {
      return markup::tagged(*Tag, Recipe.getName());
    }
  }
  return markup::escape(Recipe.getName());
}

namespace {

// Layout, positions are relative to the window. The window fills the space for
// windows on an 80x24 terminal.
constexpr cxxg::types::Size WindowSize = {79, 22};
constexpr int TabRow = 1;
constexpr int HeaderRow = 2;
constexpr int FirstRow = 3;
constexpr int LastRow = 18;
constexpr int FooterSepRow = 19;
constexpr int FooterRow = 20;
constexpr unsigned NumRows = LastRow - FirstRow + 1;

constexpr unsigned ListWidth = 21;
constexpr int Sep1X = ListWidth + 1;
constexpr unsigned MidWidth = 27;
constexpr int MidX = Sep1X + 1;
constexpr int Sep2X = Sep1X + MidWidth + 1;
constexpr int ResX = Sep2X + 1;
constexpr unsigned ResWidth = WindowSize.X - ResX - 1;

static_assert(ResX + ResWidth + 1 == WindowSize.X);
static_assert(FooterRow + 2 == static_cast<int>(WindowSize.Y));

constexpr cxxg::types::Size TooltipSize = {40, 10};
constexpr cxxg::types::Position TooltipOffset = {4, 4};

constexpr auto CanCraftColor = cxxg::types::RgbColor{40, 130, 40};
constexpr auto CanNotCraftColor = cxxg::types::RgbColor{200, 80, 55};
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

cxxg::types::TermColor getFocusColor(bool Focused) {
  return Focused ? cxxg::types::TermColor(CraftingController::FocusColor)
                 : cxxg::types::TermColor(CraftingController::DimColor);
}

} // namespace

CraftingController::CraftingController(Controller &Ctrl, entt::entity Entity,
                                       entt::registry &Reg,
                                       const CraftingDatabase &CraftingDb,
                                       const CraftingHandler &Crafter)
    : BaseRectDecorator({1, 2}, WindowSize, nullptr), Ctrl(Ctrl),
      Entity(Entity), Reg(Reg), CraftingDb(CraftingDb), Crafter(Crafter) {
  List = std::make_shared<ListSelect>(
      Pos, cxxg::types::Size{ListWidth + 2, NumRows + 2});
  // Keep the last row of the middle column free for the status
  MiddleList = std::make_shared<ListSelect>(
      Pos, cxxg::types::Size{MidWidth + 2, NumRows + 1});
  Comp = List;
  update();
}

bool CraftingController::handleInput(int Char) {
  switch (Char) {
  case Controls::CloseWindow.Char:
    return false;
  case Controls::NextTab.Char:
    selectTab(
        static_cast<Tab>((static_cast<std::size_t>(CurrentTab) + 1) % NumTabs));
    return true;
  case Controls::MoveLeft.Char:
    // Columns can be focused even if there is nothing to select in them
    if (FocusColumn > 0) {
      FocusColumn--;
    }
    return true;
  case Controls::MoveRight.Char:
    if (FocusColumn + 1 < NumColumns) {
      FocusColumn++;
    }
    return true;
  case Controls::MoveUp.Char:
  case Controls::MoveDown.Char:
    handleSelect(Char);
    return true;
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
    }
    break;

  case Tab::Imbue:
    if (Char == Controls::AddMaterial.Char) {
      // From the item list, enter switches to the materials
      if (FocusColumn == 0) {
        FocusColumn = 1;
      } else if (FocusColumn == 1) {
        handleAddMaterial();
      }
    } else if (Char == Controls::RemoveMaterial.Char) {
      handleRemoveMaterial();
    } else if (Char == Controls::Imbue.Char) {
      handleImbue();
    }
    break;

  case Tab::Salvage:
    if (Char == Controls::Salvage.Char) {
      handleSalvage(/*SalvageAll=*/false);
    } else if (Char == Controls::SalvageAll.Char) {
      handleSalvage(/*SalvageAll=*/true);
    }
    break;
  }
  return true;
}

bool CraftingController::capturesKey(int Char) const {
  // Tab selects the next tab instead of the next window
  return Char == Controls::NextTab.Char;
}

void CraftingController::update() {
  updateElements();
  ResultScroll = std::min(ResultScroll, getMaxResultScroll());

  List->setPos(Pos + cxxg::types::Position{0, HeaderRow});
  List->setSelectionColor(getFocusColor(FocusColumn == 0));
  MiddleList->setPos(Pos + cxxg::types::Position{Sep1X, HeaderRow});
  MiddleList->setSelectionColor(getFocusColor(FocusColumn == 1));
}

void CraftingController::draw(cxxg::Screen &Scr) const {
  // Clear the window, the lists draw their own background
  Rect.draw(Scr);
  List->draw(Scr);
  MiddleList->draw(Scr);

  drawFrame(Scr);

  InventoryHandler InvHandler(Entity, Reg, Crafter);
  drawMiddleStatus(Scr, InvHandler);
  drawResult(Scr, InvHandler);
}

std::string CraftingController::getInteractMsg() const {
  // The footer of the window lists all keys, keep this short to fit the HUD
  return KeyOption::getInteractMsg({Controls::NextTab, Controls::CloseWindow});
}

void CraftingController::selectTab(Tab NewTab) {
  if (NewTab == CurrentTab) {
    return;
  }
  TabSelection.at(static_cast<std::size_t>(CurrentTab)) =
      List->getSelectedElement();
  CurrentTab = NewTab;
  FocusColumn = 0;
  updateElements();
  List->selectElement(TabSelection.at(static_cast<std::size_t>(CurrentTab)));
  onLeftSelectionChanged();
}

bool CraftingController::isRecipeTab() const {
  return CurrentTab == Tab::Forge || CurrentTab == Tab::Refine;
}

void CraftingController::handleSelect(int Char) {
  switch (FocusColumn) {
  case 0: {
    const auto PrevIdx = List->getSelectedElement();
    List->handleInput(Char);
    if (PrevIdx != List->getSelectedElement()) {
      onLeftSelectionChanged();
    }
  } break;
  case 1:
    MiddleList->handleInput(Char);
    break;
  default:
    // The result can not be selected, scroll it instead
    if (Char == Controls::MoveUp.Char && ResultScroll > 0) {
      ResultScroll--;
    } else if (Char == Controls::MoveDown.Char &&
               ResultScroll < getMaxResultScroll()) {
      ResultScroll++;
    }
    break;
  }
}

void CraftingController::onLeftSelectionChanged() {
  AddedMaterials.clear();
  ResultScroll = 0;
  MiddleList->selectElement(0);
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
                 << getRecipeNameMarkup(*Recipe, Crafter.getItemDbOrFail())
                 << ".");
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
  Msg << getRecipeNameMarkup(*Recipe, Crafter.getItemDbOrFail()) << ".";
  Ctrl.publish(Msg);
}

std::optional<std::size_t> CraftingController::getSelectedItemIdx() const {
  const auto SelIdx = List->getSelectedElement();
  if (isRecipeTab() || SelIdx >= ItemIndices.size()) {
    return std::nullopt;
  }
  return ItemIndices.at(SelIdx);
}

void CraftingController::handleAddMaterial() {
  const auto ItemIdx = getSelectedItemIdx();
  const auto SelIdx = MiddleList->getSelectedElement();
  if (!ItemIdx || SelIdx >= MiddleIds.size()) {
    return;
  }

  const auto MaterialId = MiddleIds.at(SelIdx);
  AddedMaterials.push_back(MaterialId);

  // Checks both the available amount and if the material can be added
  InventoryHandler InvHandler(Entity, Reg, Crafter);
  if (!InvHandler.previewEnhanceItem(*ItemIdx, AddedMaterials)) {
    AddedMaterials.pop_back();
    Ctrl.publish(PlayerInfoMessageEvent()
                 << "You have no more "
                 << markup::escape(
                        Crafter.getItemDbOrFail().getItemProto(MaterialId).Name)
                 << ".");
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

  // The imbued item is added last, select it so it can be imbued further
  updateElements();
  const auto &Inv = Reg.get<InventoryComp>(Entity).Inv;
  auto It = std::find(ItemIndices.begin(), ItemIndices.end(), Inv.size() - 1);
  if (It != ItemIndices.end()) {
    List->selectElement(std::distance(ItemIndices.begin(), It));
  }
  FocusColumn = 0;
  onLeftSelectionChanged();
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
                 << "You can not salvage " << getItemNameMarkup(It) << ".");
    return;
  }
  ResultScroll = 0;

  PlayerInfoMessageEvent Msg;
  Msg << "You salvaged ";
  if (Dismantled > 1) {
    Msg << Dismantled << "x ";
  }
  Msg << getItemNameMarkup(It) << " into ";
  const char *Sep = "";
  for (const auto &Result : Results) {
    Msg << Sep << Result.Amount * Dismantled << "x "
        << markup::escape(Result.Name);
    Sep = ", ";
  }
  Msg << ".";
  Ctrl.publish(Msg);
}

void CraftingController::handleShowInfo() {
  std::optional<Item> It;
  switch (FocusColumn) {
  case 0:
    It = getLeftItem();
    break;
  case 1:
    It = getMiddleItem();
    break;
  default:
    It = getResultItem();
    break;
  }
  if (It) {
    Ctrl.addWindow(std::make_shared<ItemTooltip>(Pos + TooltipOffset,
                                                 TooltipSize, *It,
                                                 /*Equipped=*/false));
  }
}

std::optional<Item> CraftingController::getLeftItem() const {
  if (isRecipeTab()) {
    return getResultItem();
  }
  if (auto ItemIdx = getSelectedItemIdx()) {
    return Reg.get<InventoryComp>(Entity).Inv.getItem(*ItemIdx);
  }
  return std::nullopt;
}

std::optional<Item> CraftingController::getMiddleItem() const {
  const auto SelIdx = MiddleList->getSelectedElement();
  if (SelIdx >= MiddleIds.size()) {
    return std::nullopt;
  }
  const auto Id = MiddleIds.at(SelIdx);

  // Materials are shown as they are in the inventory
  if (CurrentTab == Tab::Imbue) {
    const auto &Inv = Reg.get<InventoryComp>(Entity).Inv;
    if (auto Idx = Inv.getItemIndexForId(Id)) {
      return Inv.getItem(*Idx);
    }
    return std::nullopt;
  }
  return Item(Crafter.getItemDbOrFail().getItemProto(Id));
}

std::optional<Item> CraftingController::getResultItem() const {
  if (isRecipeTab()) {
    // Show the plain prototype, crafted items roll their specialization when
    // they are created
    const auto *Recipe = getSelectedRecipe();
    if (!Recipe || !isSelectedRecipeKnown() ||
        Recipe->getResultItems().empty()) {
      return std::nullopt;
    }
    return Item(Crafter.getItemDbOrFail().getItemProto(
        Recipe->getResultItems().front()));
  }

  const auto ItemIdx = getSelectedItemIdx();
  if (!ItemIdx) {
    return std::nullopt;
  }
  if (CurrentTab == Tab::Imbue && !AddedMaterials.empty()) {
    InventoryHandler InvHandler(Entity, Reg, Crafter);
    return InvHandler.previewEnhanceItem(*ItemIdx, AddedMaterials);
  }
  return Reg.get<InventoryComp>(Entity).Inv.getItem(*ItemIdx);
}

void CraftingController::updateElements() {
  InventoryHandler InvHandler(Entity, Reg, Crafter);
  if (isRecipeTab()) {
    updateRecipeElements(InvHandler);
  } else {
    updateItemElements(InvHandler);
  }
}

void CraftingController::updateRecipeElements(InventoryHandler &InvHandler) {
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

  // Ingredients of the selected recipe with the amount available and needed
  MiddleIds.clear();
  std::vector<ListSelect::Element> MiddleElements;
  const auto *Recipe = getSelectedRecipe();
  if (Recipe && isSelectedRecipeKnown()) {
    for (const auto &Info : InvHandler.getIngredients(*Recipe)) {
      std::stringstream Count;
      Count << Info.Available << "/" << Info.Required;
      MiddleIds.push_back(Info.Id);
      MiddleElements.push_back(
          {formatCountLine(ItemDb.getItemProto(Info.Id).Name, Count.str(),
                           MidWidth - 1),
           Info.isAvailable() ? CanCraftColor : CanNotCraftColor});
    }
  }
  auto PrevMiddleIdx = MiddleList->getSelectedElement();
  MiddleList->setElements(MiddleElements);
  MiddleList->selectElement(PrevMiddleIdx);
}

void CraftingController::updateItemElements(InventoryHandler &InvHandler) {
  ItemIndices.clear();
  MiddleIds.clear();
  const auto *IC = Reg.try_get<InventoryComp>(Entity);
  if (!IC) {
    List->setElements({});
    MiddleList->setElements({});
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

  std::vector<ListSelect::Element> MiddleElements;
  const auto ItemIdx = getSelectedItemIdx();
  if (ItemIdx && CurrentTab == Tab::Imbue) {
    // Materials that change the selected item, one entry per kind
    const auto BaseId = Inv.getItem(*ItemIdx).getId();
    for (const auto Idx : InvHandler.getEnhancementsFor(*ItemIdx)) {
      const auto &It = Inv.getItem(Idx);
      const auto Id = ItemProtoId(It.getId());
      if (std::find(MiddleIds.begin(), MiddleIds.end(), Id) !=
          MiddleIds.end()) {
        continue;
      }
      MiddleIds.push_back(Id);

      auto Available = Inv.getItemCount(Id);
      if (Id == BaseId && Available > 0) {
        Available--;
      }
      const auto Added =
          std::count(AddedMaterials.begin(), AddedMaterials.end(), Id);
      std::stringstream Count;
      if (Added > 0) {
        Count << Added << "/";
      }
      Count << Available;
      MiddleElements.push_back(
          {formatCountLine(It.getName(), Count.str(), MidWidth - 1),
           getColorForItem(It)});
    }
  } else if (ItemIdx) {
    // What one item of the stack is salvaged into
    for (const auto &Result :
         InventoryHandler::getDismantleResults(Inv.getItem(*ItemIdx))) {
      std::stringstream Count;
      Count << Result.Amount << "x";
      MiddleIds.push_back(Result.ItemId);
      MiddleElements.push_back(
          {formatCountLine(Result.Name, Count.str(), MidWidth - 1),
           CanCraftColor});
    }
  }
  auto PrevMiddleIdx = MiddleList->getSelectedElement();
  MiddleList->setElements(MiddleElements);
  MiddleList->selectElement(PrevMiddleIdx);
}

void CraftingController::addItemLines(std::vector<ResultLine> &Lines,
                                      const Item &It, bool WithName) const {
  if (WithName) {
    Lines.push_back({It.getName(), getColorForItem(It), 1});
  }
  // Keep the last column free for the scroll markers
  const auto Text = parseColorMarkup(getItemText(It));
  WordWrap Wrap(Text.Text, ResWidth - 3);
  for (std::size_t Line = 0; Line < Wrap.getNumLines(); Line++) {
    const auto LineText = Wrap.getLine(Line);
    const auto Start = Wrap.getLineStart(Line);
    Lines.push_back({std::string(LineText), NoColor, 2,
                     getSpansInRange(Text, Start, Start + LineText.size())});
  }
}

std::vector<CraftingController::ResultLine>
CraftingController::getResultLines(InventoryHandler &InvHandler) const {
  std::vector<ResultLine> Lines;
  const auto &ItemDb = Crafter.getItemDbOrFail();

  if (isRecipeTab()) {
    const auto *Recipe = getSelectedRecipe();
    if (!Recipe || Recipe->getResultItems().empty()) {
      return Lines;
    }
    if (!isSelectedRecipeKnown()) {
      std::stringstream SS;
      SS << "??? ("
         << ItemDb.getItemProto(Recipe->getResultItems().front()).Type << ")";
      Lines.push_back({SS.str(), DimColor, 1});
      return Lines;
    }

    // Results, followed by the item text of the first one
    const auto Results = groupIds(Recipe->getResultItems());
    for (const auto &[ItId, Count] : Results) {
      const Item It(ItemDb.getItemProto(ItId));
      std::stringstream Name;
      if (Count > 1) {
        Name << Count << "x ";
      }
      Name << It.getName();
      Lines.push_back({Name.str(), getColorForItem(It), 1});
      if (ItemDb.getItemSpec(ItId)) {
        Lines.push_back({"+ random bonus", DimColor, 2});
      }
    }
    addItemLines(Lines, Item(ItemDb.getItemProto(Results.front().first)),
                 /*WithName=*/false);
    return Lines;
  }

  const auto ItemIdx = getSelectedItemIdx();
  if (!ItemIdx) {
    return Lines;
  }
  const auto &Base = Reg.get<InventoryComp>(Entity).Inv.getItem(*ItemIdx);
  if (CurrentTab == Tab::Salvage) {
    addItemLines(Lines, Base);
    return Lines;
  }

  // Imbue: the result is only shown once there is something to preview
  if (AddedMaterials.empty()) {
    WordWrap Wrap("Add materials to see the imbued item.", ResWidth - 3);
    for (std::size_t Line = 0; Line < Wrap.getNumLines(); Line++) {
      Lines.push_back({std::string(Wrap.getLine(Line)), DimColor, 1});
    }
    return Lines;
  }

  // Imbue: added materials in order, then the preview of the imbued item
  for (const auto &Id : AddedMaterials) {
    Lines.push_back({"+ " + ItemDb.getItemProto(Id).Name, CanCraftColor, 1});
  }
  auto Preview = InvHandler.previewEnhanceItem(*ItemIdx, AddedMaterials);
  if (!Preview) {
    Lines.push_back({"Can not be combined", CanNotCraftColor, 1});
    return Lines;
  }
  Lines.push_back({"Becomes:", HeaderColor, 1});
  addItemLines(Lines, *Preview);
  return Lines;
}

std::size_t CraftingController::getMaxResultScroll() const {
  InventoryHandler InvHandler(Entity, Reg, Crafter);
  const auto NumLines = getResultLines(InvHandler).size();
  return NumLines > NumRows ? NumLines - NumRows : 0;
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

  // Column separators and headers, the focused column is highlighted
  Frame::drawFrameHLine(Scr, At(0, HeaderRow), Size.X, NoColor);
  Frame::drawFrameHLine(Scr, At(0, FooterSepRow), Size.X, NoColor);
  for (int Row = HeaderRow; Row <= FooterSepRow; Row++) {
    const char C = (Row == HeaderRow || Row == FooterSepRow) ? '+' : '|';
    Scr[Pos.Y + Row][Pos.X + Sep1X] = C;
    Scr[Pos.Y + Row][Pos.X + Sep2X] = C;
  }

  std::array<const char *, NumColumns> Headers = {"Recipes", "Ingredients",
                                                  "Result"};
  if (CurrentTab == Tab::Imbue) {
    Headers = {"Items", "Materials", "Result"};
  } else if (CurrentTab == Tab::Salvage) {
    Headers = {"Items", "You get", "Item"};
  }
  const std::array<int, NumColumns> HeaderXs = {2, Sep1X + 2, Sep2X + 2};
  for (std::size_t Idx = 0; Idx < NumColumns; ++Idx) {
    const bool Focused = Idx == FocusColumn;
    Scr[Pos.Y + HeaderRow][Pos.X + HeaderXs.at(Idx)]
        << "[" << (Focused ? FocusColor : HeaderColor) << Headers.at(Idx)
        << NoColor << "]";
  }

  // Footer with the key hints
  std::stringstream Footer;
  Footer << "[Tab] tab  [<>] column  [^v] "
         << (FocusColumn + 1 == NumColumns ? "scroll" : "select") << "  ";
  switch (CurrentTab) {
  case Tab::Forge:
  case Tab::Refine:
    Footer << "[x] craft  [A] craft all  ";
    break;
  case Tab::Imbue:
    Footer << "[e] add  [d] undo  [x] imbue  ";
    break;
  case Tab::Salvage:
    Footer << "[x] salvage  [A] all  ";
    break;
  }
  Footer << "[q] info";
  Scr[Pos.Y + FooterRow][Pos.X + 2] << DimColor << cxxg::RWidth(Size.X - 4)
                                    << Footer.str() << NoColor;
}

void CraftingController::drawMiddleStatus(cxxg::Screen &Scr,
                                          InventoryHandler &InvHandler) const {
  const int MX = Pos.X + MidX;
  const auto Status = [&](cxxg::types::TermColor Color,
                          const std::string &Text) {
    Scr[Pos.Y + LastRow][MX + 1] << Color << cxxg::RWidth(MidWidth - 1) << Text
                                 << NoColor;
  };
  const auto LeftEmpty = [&](const char *Text) {
    Scr[Pos.Y + FirstRow][Pos.X + 2] << DimColor << Text << NoColor;
  };

  switch (CurrentTab) {
  case Tab::Forge:
  case Tab::Refine: {
    const auto *Recipe = getSelectedRecipe();
    if (!Recipe) {
      LeftEmpty("No recipes");
      return;
    }
    if (!isSelectedRecipeKnown()) {
      WordWrap Wrap("You do not know this recipe yet. Books of crafting teach "
                    "new recipes.",
                    MidWidth - 2);
      int Row = FirstRow;
      for (std::size_t Line = 0; Line < Wrap.getNumLines(); Line++) {
        Scr[Pos.Y + Row++][MX + 1] << DimColor << Wrap.getLine(Line) << NoColor;
      }
      return;
    }
    const auto MaxCount = InvHandler.getMaxCraftCount(*Recipe);
    if (MaxCount > 0) {
      std::stringstream SS;
      SS << "Can craft " << MaxCount << "x";
      Status(CanCraftColor, SS.str());
    } else {
      Status(CanNotCraftColor, "Missing ingredients");
    }
  } break;

  case Tab::Imbue:
    if (!getSelectedItemIdx()) {
      LeftEmpty("Nothing to imbue");
      return;
    }
    if (MiddleIds.empty()) {
      Scr[Pos.Y + FirstRow][MX + 1] << DimColor << "No matching materials"
                                    << NoColor;
    }
    if (AddedMaterials.empty()) {
      Status(DimColor, "[e] add materials");
    } else {
      std::stringstream SS;
      SS << AddedMaterials.size() << " added, [x] imbue";
      Status(CanCraftColor, SS.str());
    }
    break;

  case Tab::Salvage:
    if (auto ItemIdx = getSelectedItemIdx()) {
      std::stringstream SS;
      SS << "per item, "
         << Reg.get<InventoryComp>(Entity).Inv.getItem(*ItemIdx).StackSize
         << " in stack";
      Status(DimColor, SS.str());
    } else {
      LeftEmpty("Nothing to salvage");
    }
    break;
  }
}

void CraftingController::drawResult(cxxg::Screen &Scr,
                                    InventoryHandler &InvHandler) const {
  const auto Lines = getResultLines(InvHandler);

  // update() limits the scrolling to the last page, limit it here as well so
  // a window drawn without an update stays inside its result
  const auto MaxScroll =
      Lines.size() > NumRows ? Lines.size() - NumRows : std::size_t(0);
  const auto Scroll = std::min(ResultScroll, MaxScroll);

  const int X = Pos.X + ResX;
  for (std::size_t Row = 0; Row < NumRows; Row++) {
    const auto LineIdx = Scroll + Row;
    if (LineIdx >= Lines.size()) {
      break;
    }
    const auto &Line = Lines.at(LineIdx);
    auto Out = Scr[Pos.Y + FirstRow + static_cast<int>(Row)][X + Line.Indent];
    Out << cxxg::RWidth(ResWidth - 1 - Line.Indent);
    writeColored(Out, Line.Text, Line.Spans, Line.Color);
    Out << NoColor;
  }

  // Markers if there is more to scroll
  const int MarkerX = X + static_cast<int>(ResWidth) - 1;
  const auto MarkerColor = getFocusColor(FocusColumn + 1 == NumColumns);
  if (Scroll > 0) {
    Scr[Pos.Y + FirstRow][MarkerX] << MarkerColor << "^" << NoColor;
  }
  if (Scroll < MaxScroll) {
    Scr[Pos.Y + LastRow][MarkerX] << MarkerColor << "v" << NoColor;
  }
}

} // namespace rogue::ui
