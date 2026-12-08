/// rogue_query: answers questions about Rogue's game data from the command
/// line. The queries live in the library (rogue/Query/), this file only reads
/// the arguments and prints the results as text or JSON.

#include <algorithm>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <optional>
#include <rapidjson/ostreamwrapper.h>
#include <rapidjson/prettywriter.h>
#include <rogue/Context.h>
#include <rogue/CraftingDatabase.h>
#include <rogue/CraftingHandler.h>
#include <rogue/EventHub.h>
#include <rogue/ItemDatabase.h>
#include <rogue/ItemEffect.h>
#include <rogue/Query/DataPaths.h>
#include <rogue/Query/FloorSurvey.h>
#include <rogue/Query/GameData.h>
#include <rogue/Query/LootSources.h>
#include <rogue/Query/LootStatistics.h>
#include <rogue/Query/RecipeCost.h>
#include <rogue/Random.h>
#include <rogue/TextMarkup.h>
#include <rogue/UI/Item.h>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace {

using rogue::query::GameData;
using JsonWriter = rapidjson::PrettyWriter<rapidjson::OStreamWrapper>;

/// Wrong use of the command line, answered with the usage
struct UsageError : std::runtime_error {
  using std::runtime_error::runtime_error;
};

struct Arguments {
  rogue::query::DataPathOptions Data;
  bool Json = false;
  bool Help = false;
  std::optional<unsigned> Seed;
  /// Dropped items that recipe crafts all the same
  std::vector<std::string> Craft;
  bool CraftAll = false;
  /// recipe counts the items of breakables in a run's yield
  bool Breakables = false;
  /// The command and its arguments
  std::vector<std::string> Positional;
};

void printUsage(std::ostream &Out, const char *PrgName) {
  Out << "usage: " << PrgName << " [options] <command> [arguments]\n"
      << "\n"
      << "commands:\n"
      << "  items                  All item prototypes with id and type\n"
      << "  item <name> [rolls]    Creates the item <rolls> times (default 1)\n"
      << "                         and prints what each one became\n"
      << "  create-all [rolls]     Creates every item <rolls> times\n"
      << "  tables                 All loot tables with rolls and slots\n"
      << "  loot <table> [rolls]   Opens the loot table <rolls> times\n"
      << "                         (default 100) and prints each item's\n"
      << "                         chance and average count\n"
      << "  entity <name> [rolls]  An entity template with its loot table and\n"
      << "                         what it leaves to the player in <rolls>\n"
      << "                         openings or deaths (default 1000)\n"
      << "  users <table>          The tables and entities that use a loot\n"
      << "                         table, also through other tables\n"
      << "  sources <item> [rolls] Every entity and table that can drop the\n"
      << "                         item, with its chance in each\n"
      << "                         (default 1000 rolls per source)\n"
      << "  floors <dungeon> [runs] Generates the dungeon's floors <runs>\n"
      << "                         times (default 100) and counts containers,\n"
      << "                         creatures, breakables and their items per\n"
      << "                         floor and per run, every creature killed\n"
      << "  recipe <name> [runs]   What crafting the recipe takes, down to "
         "the\n"
      << "                         materials, and how many runs of each\n"
      << "                         dungeon (default 20) gather them\n"
      << "\n"
      << "options:\n"
      << "  --data <dir>           Data directory, sets every database\n"
      << "                         (default: data next to the binary)\n"
      << "  --item-db <file>       Replaces the item database\n"
      << "  --entity-db <file>     Replaces the entity database\n"
      << "  --level-db <file>      Replaces the level database\n"
      << "  --crafting-db <file>   Replaces the crafting database\n"
      << "  --schemas <dir>        Replaces the schema directory\n"
      << "  --seed <value>         Seed of the random generator\n"
      << "  --craft <item>         recipe: craft the item, though it drops\n"
      << "  --craft-all            recipe: craft every item a recipe makes\n"
      << "  --breakables           recipe: count what trees, rubble and\n"
      << "                         cocoons leave, every one broken\n"
      << "  --json                 Prints JSON instead of text\n"
      << "  -h, --help             Prints this help\n"
      << "\n"
      << "A database given on its own takes precedence over --data. Without\n"
      << "--data every database and --schemas are needed.\n";
}

Arguments parseArguments(int Argc, char *Argv[]) {
  Arguments Args;
  for (int Idx = 1; Idx < Argc; ++Idx) {
    const std::string Arg = Argv[Idx];
    auto Value = [&]() -> std::string {
      if (Idx + 1 >= Argc) {
        throw UsageError("missing value for " + Arg);
      }
      return Argv[++Idx];
    };
    if (Arg == "-h" || Arg == "--help") {
      Args.Help = true;
    } else if (Arg == "--json") {
      Args.Json = true;
    } else if (Arg == "--data") {
      Args.Data.DataDir = Value();
    } else if (Arg == "--item-db") {
      Args.Data.ItemDb = Value();
    } else if (Arg == "--entity-db") {
      Args.Data.EntityDb = Value();
    } else if (Arg == "--level-db") {
      Args.Data.LevelDb = Value();
    } else if (Arg == "--crafting-db") {
      Args.Data.CraftingDb = Value();
    } else if (Arg == "--schemas") {
      Args.Data.SchemaDir = Value();
    } else if (Arg == "--craft") {
      Args.Craft.push_back(Value());
    } else if (Arg == "--craft-all") {
      Args.CraftAll = true;
    } else if (Arg == "--breakables") {
      Args.Breakables = true;
    } else if (Arg == "--seed") {
      Args.Seed = static_cast<unsigned>(std::stoul(Value()));
    } else if (Arg.size() > 1 && Arg[0] == '-') {
      throw UsageError("unknown option: " + Arg);
    } else {
      Args.Positional.push_back(Arg);
    }
  }
  return Args;
}

/// The data directory of the build (next to the binary) or of an installation
std::filesystem::path getDefaultDataDir(const char *Argv0) {
  const auto BinDir = std::filesystem::path(Argv0).parent_path();
  if (std::filesystem::exists(BinDir / "data")) {
    return BinDir / "data";
  }
  return BinDir / ".." / "shared" / "data";
}

unsigned getCount(const std::vector<std::string> &Positional, std::size_t Idx,
                  unsigned Default) {
  return Idx < Positional.size()
             ? static_cast<unsigned>(std::stoul(Positional.at(Idx)))
             : Default;
}

void expectArguments(const std::vector<std::string> &Positional,
                     std::size_t Min, std::size_t Max) {
  if (Positional.size() < Min + 1 || Positional.size() > Max + 1) {
    throw UsageError("wrong number of arguments for " + Positional.at(0));
  }
}

template <typename T> std::string toString(const T &Value) {
  std::stringstream SS;
  SS << Value;
  return SS.str();
}

void writeString(JsonWriter &Writer, const char *Key,
                 const std::string &Value) {
  Writer.Key(Key);
  Writer.String(Value.c_str(), static_cast<rapidjson::SizeType>(Value.size()));
}

// items ----------------------------------------------------------------------

int runItems(const GameData &Data, bool Json) {
  const auto &Protos = Data.ItemDb.getItemProtos();
  if (!Json) {
    for (const auto &[Id, Proto] : Protos) {
      std::cout << Id << ": " << Proto.Name << " [" << Proto.Type << "]\n";
    }
    return 0;
  }
  rapidjson::OStreamWrapper OSW(std::cout);
  JsonWriter Writer(OSW);
  Writer.StartArray();
  for (const auto &[Id, Proto] : Protos) {
    Writer.StartObject();
    Writer.Key("id");
    Writer.Int(Id);
    writeString(Writer, "name", Proto.Name);
    writeString(Writer, "type", toString(Proto.Type));
    Writer.EndObject();
  }
  Writer.EndArray();
  std::cout << std::endl;
  return 0;
}

// item, create-all -----------------------------------------------------------

void printItemText(const rogue::Item &It, std::size_t Idx) {
  static const std::string LineSep(80, '-');
  std::cout << LineSep << "\n"
            << "[" << Idx << "]: Id: " << It.getId() << " " << It.getName()
            << " | " << It.getQualifierName() << "\n"
            << LineSep << "\n"
            << It.getDescription() << "\n"
            << LineSep << "\n"
            << "Type: " << It.getType() << "\n"
            << "Capabilities: " << It.getCapabilityFlags().flagString() << "\n"
            << LineSep << "\n"
            << "Effects:\n";
  for (const auto &EffInfo : It.getAllEffects()) {
    std::cout << " - Attrs: " << EffInfo.Attributes << "\n"
              << "   Effect: " << EffInfo.Effect->getName() << "\n";
  }
  std::cout << "\n"
            << LineSep << "\n"
            << "In Game Description:\n"
            << LineSep << "\n"
            << rogue::markup::toPlainText(rogue::ui::getItemText(It)) << "\n";
}

void writeItemJson(JsonWriter &Writer, const rogue::Item &It) {
  Writer.StartObject();
  Writer.Key("id");
  Writer.Int(It.getId());
  writeString(Writer, "name", It.getName());
  writeString(Writer, "qualifier", It.getQualifierName());
  writeString(Writer, "description", It.getDescription());
  writeString(Writer, "type", toString(It.getType()));
  writeString(Writer, "capabilities", It.getCapabilityFlags().flagString());
  Writer.Key("effects");
  Writer.StartArray();
  for (const auto &EffInfo : It.getAllEffects()) {
    Writer.StartObject();
    writeString(Writer, "attributes", toString(EffInfo.Attributes));
    writeString(Writer, "effect", EffInfo.Effect->getName());
    Writer.EndObject();
  }
  Writer.EndArray();
  writeString(Writer, "text",
              rogue::markup::toPlainText(rogue::ui::getItemText(It)));
  Writer.EndObject();
}

int runCreateItems(const GameData &Data,
                   const std::vector<rogue::ItemProtoId> &Ids, unsigned Rolls,
                   bool Json) {
  std::optional<rapidjson::OStreamWrapper> OSW;
  std::optional<JsonWriter> Writer;
  if (Json) {
    OSW.emplace(std::cout);
    Writer.emplace(*OSW);
    Writer->StartArray();
  }
  for (const auto Id : Ids) {
    for (unsigned I = 0; I < Rolls; ++I) {
      const auto It = Data.ItemDb.createItem(Id);
      if (Json) {
        writeItemJson(*Writer, It);
      } else {
        printItemText(It, I);
      }
    }
  }
  if (Json) {
    Writer->EndArray();
  }
  std::cout << std::endl;
  return 0;
}

int runItem(const GameData &Data, const std::vector<std::string> &Positional,
            bool Json) {
  expectArguments(Positional, 1, 2);
  const auto Id = Data.ItemDb.getItemId(Positional.at(1));
  return runCreateItems(Data, {Id}, getCount(Positional, 2, 1), Json);
}

int runCreateAll(const GameData &Data,
                 const std::vector<std::string> &Positional, bool Json) {
  expectArguments(Positional, 0, 1);
  std::vector<rogue::ItemProtoId> Ids;
  for (const auto &[Id, Proto] : Data.ItemDb.getItemProtos()) {
    Ids.push_back(Id);
  }
  return runCreateItems(Data, Ids, getCount(Positional, 1, 1), Json);
}

// tables ---------------------------------------------------------------------

int runTables(const GameData &Data, bool Json) {
  const auto &Tables = Data.ItemDb.getLootTables();
  if (!Json) {
    for (const auto &[Name, Table] : Tables) {
      std::cout << std::left << std::setw(40) << Name
                << " rolls=" << std::setw(2) << Table->getRolls()
                << " slots=" << Table->getSlots().size()
                << " guaranteed=" << Table->getGuaranteedSlots().size() << "\n";
    }
    return 0;
  }
  rapidjson::OStreamWrapper OSW(std::cout);
  JsonWriter Writer(OSW);
  Writer.StartArray();
  for (const auto &[Name, Table] : Tables) {
    Writer.StartObject();
    writeString(Writer, "name", Name);
    Writer.Key("rolls");
    Writer.Uint(Table->getRolls());
    Writer.Key("slots");
    Writer.Uint(static_cast<unsigned>(Table->getSlots().size()));
    Writer.Key("guaranteed_slots");
    Writer.Uint(static_cast<unsigned>(Table->getGuaranteedSlots().size()));
    Writer.EndObject();
  }
  Writer.EndArray();
  std::cout << std::endl;
  return 0;
}

// loot -----------------------------------------------------------------------

void printLootStats(const GameData &Data,
                    const rogue::query::LootStatistics &Stats) {
  std::cout << std::left << std::setw(32) << "Item" << std::right
            << std::setw(9) << "Chance" << std::setw(10) << "Per drop"
            << std::setw(10) << "Per open" << std::setw(9) << "Count"
            << "\n";
  for (const auto &ItemStats : Stats.Items) {
    std::cout << std::left << std::setw(32)
              << Data.ItemDb.getItemProto(ItemStats.ItId).Name << std::right
              << std::fixed << std::setprecision(2) << std::setw(8)
              << Stats.getChancePercent(ItemStats) << "%" << std::setw(10)
              << Stats.getCountPerDrop(ItemStats) << std::setw(10)
              << Stats.getCountPerRoll(ItemStats) << std::setw(9)
              << ItemStats.Count << "\n";
  }
}

void writeItemStatsJson(JsonWriter &Writer, const GameData &Data,
                        const rogue::query::LootStatistics &Stats,
                        const rogue::query::LootItemStats &ItemStats) {
  Writer.StartObject();
  writeString(Writer, "name", Data.ItemDb.getItemProto(ItemStats.ItId).Name);
  Writer.Key("count");
  Writer.Uint(ItemStats.Count);
  Writer.Key("occurrences");
  Writer.Uint(ItemStats.Occurrences);
  Writer.Key("chance_percent");
  Writer.Double(Stats.getChancePercent(ItemStats));
  Writer.Key("count_per_drop");
  Writer.Double(Stats.getCountPerDrop(ItemStats));
  Writer.Key("count_per_roll");
  Writer.Double(Stats.getCountPerRoll(ItemStats));
  Writer.EndObject();
}

/// The keys rolls, total and items of a JSON object
void writeLootStatsJson(JsonWriter &Writer, const GameData &Data,
                        const rogue::query::LootStatistics &Stats) {
  Writer.Key("rolls");
  Writer.Uint(Stats.Rolls);
  Writer.Key("total");
  Writer.Uint(Stats.Total);
  Writer.Key("items");
  Writer.StartArray();
  for (const auto &ItemStats : Stats.Items) {
    writeItemStatsJson(Writer, Data, Stats, ItemStats);
  }
  Writer.EndArray();
}

int runLoot(const GameData &Data, const std::vector<std::string> &Positional,
            unsigned Seed, bool Json) {
  expectArguments(Positional, 1, 2);
  const auto &TableName = Positional.at(1);
  const auto &Table = Data.ItemDb.getLootTable(TableName);
  const auto Stats =
      rogue::query::simulateLoot(*Table, getCount(Positional, 2, 100));

  if (!Json) {
    std::cout << "Loot table " << TableName << ": " << Stats.Rolls
              << " openings, seed " << Seed << ", " << Stats.Total
              << " items\n\n";
    printLootStats(Data, Stats);
    return 0;
  }

  rapidjson::OStreamWrapper OSW(std::cout);
  JsonWriter Writer(OSW);
  Writer.StartObject();
  writeString(Writer, "table", TableName);
  Writer.Key("seed");
  Writer.Uint(Seed);
  writeLootStatsJson(Writer, Data, Stats);
  Writer.EndObject();
  std::cout << std::endl;
  return 0;
}

// entity ---------------------------------------------------------------------

int runEntity(const GameData &Data, const std::vector<std::string> &Positional,
              unsigned Seed, bool Json) {
  expectArguments(Positional, 1, 2);
  const auto &Name = Positional.at(1);
  const auto Id = Data.EntityDb.getEntityTemplateId(Name);
  const auto &Info = Data.EntityDb.getEntityTemplate(Id);
  const auto Tables = rogue::query::getEntityLootTables(Data.EntityDb);
  const auto TableIt = Tables.find(Name);
  const auto Stats = rogue::query::simulateEntityLoot(
      Data.EntityDb, Id, getCount(Positional, 2, 1000));

  if (!Json) {
    std::cout << "Entity " << Name;
    if (Info.DisplayName) {
      std::cout << " (" << *Info.DisplayName << ")";
    }
    std::cout << "\n";
    if (Info.Description) {
      std::cout << *Info.Description << "\n";
    }
    std::cout << "\n"
              << "Loot table: "
              << (TableIt != Tables.end() ? TableIt->second : "none") << "\n"
              << "Assemblers:";
    for (const auto &[AsmName, Asm] : Info.Assemblers) {
      std::cout << " " << AsmName;
    }
    std::cout << "\n\nWhat it leaves to the player in " << Stats.Rolls
              << " openings or deaths, seed " << Seed << ", " << Stats.Total
              << " items\n\n";
    printLootStats(Data, Stats);
    return 0;
  }

  rapidjson::OStreamWrapper OSW(std::cout);
  JsonWriter Writer(OSW);
  Writer.StartObject();
  writeString(Writer, "name", Name);
  auto WriteOptional = [&Writer](const char *Key,
                                 const std::optional<std::string> &Value) {
    Writer.Key(Key);
    if (Value) {
      Writer.String(Value->c_str());
    } else {
      Writer.Null();
    }
  };
  WriteOptional("display_name", Info.DisplayName);
  WriteOptional("description", Info.Description);
  Writer.Key("loot_table");
  if (TableIt != Tables.end()) {
    Writer.String(TableIt->second.c_str());
  } else {
    Writer.Null();
  }
  Writer.Key("assemblers");
  Writer.StartArray();
  for (const auto &[AsmName, Asm] : Info.Assemblers) {
    Writer.String(AsmName.c_str());
  }
  Writer.EndArray();
  Writer.Key("seed");
  Writer.Uint(Seed);
  writeLootStatsJson(Writer, Data, Stats);
  Writer.EndObject();
  std::cout << std::endl;
  return 0;
}

// users ----------------------------------------------------------------------

int runUsers(const GameData &Data, const std::vector<std::string> &Positional,
             bool Json) {
  expectArguments(Positional, 1, 1);
  const auto &Table = Positional.at(1);
  Data.ItemDb.getLootTable(Table); // Throws for an unknown table
  const rogue::query::LootTableIndex Index(Data.ItemDb);
  const auto Tables = Index.getTablesUsing(Table);
  auto WithTable = Tables;
  WithTable.insert(Table);
  const auto Entities =
      rogue::query::getEntitiesUsing(Data.EntityDb, WithTable);
  const auto EntityTables = rogue::query::getEntityLootTables(Data.EntityDb);
  const auto Enhanced = Index.getItemsEnhancedBy(Table);
  auto IsDirect = [&Index, &Table](const std::string &User) {
    return Index.getReferences(User).count(Table) > 0;
  };

  if (!Json) {
    std::cout << "Loot table " << Table << " is used by\n\ntables:\n";
    for (const auto &User : Tables) {
      std::cout << "  " << User << (IsDirect(User) ? " (directly)" : "")
                << "\n";
    }
    std::cout << "\nentities, with their loot table:\n";
    for (const auto &Entity : Entities) {
      std::cout << "  " << Entity << " (" << EntityTables.at(Entity) << ")\n";
    }
    std::cout << "\nitems that roll their enhancements from it:\n";
    for (const auto Id : Enhanced) {
      std::cout << "  " << Data.ItemDb.getItemProto(Id).Name << "\n";
    }
    return 0;
  }

  rapidjson::OStreamWrapper OSW(std::cout);
  JsonWriter Writer(OSW);
  Writer.StartObject();
  writeString(Writer, "table", Table);
  Writer.Key("tables");
  Writer.StartArray();
  for (const auto &User : Tables) {
    Writer.StartObject();
    writeString(Writer, "name", User);
    Writer.Key("direct");
    Writer.Bool(IsDirect(User));
    Writer.EndObject();
  }
  Writer.EndArray();
  Writer.Key("entities");
  Writer.StartArray();
  for (const auto &Entity : Entities) {
    Writer.StartObject();
    writeString(Writer, "name", Entity);
    writeString(Writer, "loot_table", EntityTables.at(Entity));
    Writer.EndObject();
  }
  Writer.EndArray();
  Writer.Key("enhanced_items");
  Writer.StartArray();
  for (const auto Id : Enhanced) {
    Writer.String(Data.ItemDb.getItemProto(Id).Name.c_str());
  }
  Writer.EndArray();
  Writer.EndObject();
  std::cout << std::endl;
  return 0;
}

// sources --------------------------------------------------------------------

struct ItemSource {
  std::string Name;
  /// The entity's loot table, empty for a table
  std::string LootTable;
  rogue::query::LootStatistics Stats;
  rogue::query::LootItemStats ItemStats;
};

int runSources(const GameData &Data, const std::vector<std::string> &Positional,
               unsigned Seed, bool Json) {
  expectArguments(Positional, 1, 2);
  const auto &ItemName = Positional.at(1);
  const auto ItId = Data.ItemDb.getItemId(ItemName);
  const auto Rolls = getCount(Positional, 2, 1000);
  const rogue::query::LootTableIndex Index(Data.ItemDb);
  const auto Tables = Index.getTablesDropping(ItId);
  const auto EntityTables = rogue::query::getEntityLootTables(Data.EntityDb);

  auto FindItem = [ItId](const rogue::query::LootStatistics &Stats) {
    for (const auto &ItemStats : Stats.Items) {
      if (ItemStats.ItId == ItId) {
        return ItemStats;
      }
    }
    return rogue::query::LootItemStats{ItId, 0, 0};
  };
  auto ByCountPerRoll = [](const ItemSource &Lhs, const ItemSource &Rhs) {
    return Lhs.Stats.getCountPerRoll(Lhs.ItemStats) >
           Rhs.Stats.getCountPerRoll(Rhs.ItemStats);
  };

  // Entities whose table can drop the item, but that left none of it in the
  // openings: they keep it equipped, or it is rarer than the rolls show
  std::vector<std::string> NeverLeft;
  std::vector<ItemSource> Entities;
  for (const auto &Entity :
       rogue::query::getEntitiesUsing(Data.EntityDb, Tables)) {
    auto Stats = rogue::query::simulateEntityLoot(
        Data.EntityDb, Data.EntityDb.getEntityTemplateId(Entity), Rolls);
    const auto ItemStats = FindItem(Stats);
    if (ItemStats.Count == 0) {
      NeverLeft.push_back(Entity);
      continue;
    }
    Entities.push_back({Entity, EntityTables.at(Entity), Stats, ItemStats});
  }
  std::stable_sort(Entities.begin(), Entities.end(), ByCountPerRoll);

  std::vector<ItemSource> TableSources;
  for (const auto &Table : Tables) {
    auto Stats =
        rogue::query::simulateLoot(*Data.ItemDb.getLootTable(Table), Rolls);
    TableSources.push_back({Table, "", Stats, FindItem(Stats)});
  }
  std::stable_sort(TableSources.begin(), TableSources.end(), ByCountPerRoll);

  if (!Json) {
    auto Print = [](const ItemSource &Source) {
      std::cout << std::left << std::setw(32) << Source.Name << std::right
                << std::fixed << std::setprecision(2) << std::setw(8)
                << Source.Stats.getChancePercent(Source.ItemStats) << "%"
                << std::setw(10)
                << Source.Stats.getCountPerDrop(Source.ItemStats)
                << std::setw(10)
                << Source.Stats.getCountPerRoll(Source.ItemStats);
      if (!Source.LootTable.empty()) {
        std::cout << "  " << Source.LootTable;
      }
      std::cout << "\n";
    };
    std::cout << ItemName << ": " << Rolls << " openings or deaths per source, "
              << "seed " << Seed << "\n\n"
              << std::left << std::setw(32) << "Entity" << std::right
              << std::setw(9) << "Chance" << std::setw(10) << "Per drop"
              << std::setw(10) << "Per open" << "  Loot table\n";
    for (const auto &Source : Entities) {
      Print(Source);
    }
    std::cout << "\n"
              << std::left << std::setw(32) << "Loot table" << std::right
              << std::setw(9) << "Chance" << std::setw(10) << "Per drop"
              << std::setw(10) << "Per open" << "\n";
    for (const auto &Source : TableSources) {
      Print(Source);
    }
    if (!NeverLeft.empty()) {
      std::cout << "\nNot left in " << Rolls
                << " openings or deaths, kept equipped or too rare for the "
                   "rolls:";
      for (const auto &Entity : NeverLeft) {
        std::cout << " " << Entity;
      }
      std::cout << "\n";
    }
    return 0;
  }

  rapidjson::OStreamWrapper OSW(std::cout);
  JsonWriter Writer(OSW);
  auto Write = [&Writer, &Data](const char *Key,
                                const std::vector<ItemSource> &Sources) {
    Writer.Key(Key);
    Writer.StartArray();
    for (const auto &Source : Sources) {
      Writer.StartObject();
      writeString(Writer, "name", Source.Name);
      if (!Source.LootTable.empty()) {
        writeString(Writer, "loot_table", Source.LootTable);
      }
      Writer.Key("rolls");
      Writer.Uint(Source.Stats.Rolls);
      Writer.Key("item");
      writeItemStatsJson(Writer, Data, Source.Stats, Source.ItemStats);
      Writer.EndObject();
    }
    Writer.EndArray();
  };
  Writer.StartObject();
  writeString(Writer, "item", ItemName);
  Writer.Key("seed");
  Writer.Uint(Seed);
  Write("entities", Entities);
  Write("tables", TableSources);
  Writer.Key("not_left");
  Writer.StartArray();
  for (const auto &Entity : NeverLeft) {
    Writer.String(Entity.c_str());
  }
  Writer.EndArray();
  Writer.EndObject();
  std::cout << std::endl;
  return 0;
}

// floors ---------------------------------------------------------------------

const char *getKindName(rogue::query::LootSourceKind Kind) {
  switch (Kind) {
  case rogue::query::LootSourceKind::Container:
    return "container";
  case rogue::query::LootSourceKind::Creature:
    return "creature";
  case rogue::query::LootSourceKind::Breakable:
    return "breakable";
  case rogue::query::LootSourceKind::Other:
    break;
  }
  return "other";
}

/// Names with their summaries, the highest mean first
template <typename K, typename NameFn>
std::vector<std::pair<std::string, rogue::query::CountSummary>>
sortByMean(const std::map<K, rogue::query::CountSummary> &Summaries,
           NameFn Name) {
  std::vector<std::pair<std::string, rogue::query::CountSummary>> Sorted;
  for (const auto &[Key, Summary] : Summaries) {
    Sorted.emplace_back(Name(Key), Summary);
  }
  std::stable_sort(Sorted.begin(), Sorted.end(),
                   [](const auto &Lhs, const auto &Rhs) {
                     return Lhs.second.Mean > Rhs.second.Mean;
                   });
  return Sorted;
}

void printSummaryRows(
    const char *Title,
    const std::vector<std::pair<std::string, rogue::query::CountSummary>>
        &Rows) {
  std::cout << "  " << std::left << std::setw(34) << Title << std::right
            << std::setw(8) << "Mean" << std::setw(6) << "Min" << std::setw(6)
            << "Max" << "\n";
  if (Rows.empty()) {
    std::cout << "    none\n";
  }
  for (const auto &[Name, Summary] : Rows) {
    std::cout << "    " << std::left << std::setw(32) << Name << std::right
              << std::fixed << std::setprecision(2) << std::setw(8)
              << Summary.Mean << std::setw(6) << Summary.Min << std::setw(6)
              << Summary.Max << "\n";
  }
}

void printSurveySummary(const GameData &Data,
                        const rogue::query::SurveySummary &Summary) {
  auto ItemName = [&Data](rogue::ItemProtoId Id) {
    return Data.ItemDb.getItemProto(Id).Name;
  };
  using Kind = rogue::query::LootSourceKind;
  for (const auto &[K, Title] :
       {std::make_pair(Kind::Container, "Containers, opened"),
        std::make_pair(Kind::Creature, "Creatures, killed"),
        std::make_pair(Kind::Breakable, "Breakables, broken")}) {
    std::map<std::string, rogue::query::CountSummary> OfKind;
    for (const auto &[Name, Count] : Summary.Entities) {
      if (Summary.Kinds.at(Name) == K) {
        OfKind[Name] = Count;
      }
    }
    printSummaryRows(Title,
                     sortByMean(OfKind, [](const auto &N) { return N; }));
  }
  printSummaryRows("Items in containers",
                   sortByMean(Summary.ContainerItems, ItemName));
  printSummaryRows("Items left by the killed",
                   sortByMean(Summary.CreatureItems, ItemName));
  printSummaryRows("Items left by the broken",
                   sortByMean(Summary.BreakableItems, ItemName));
  if (!Summary.Spawners.empty()) {
    std::cout << "  Spawners, what they spawn is not counted:\n";
    for (const auto &[Spawner, Spawned] : Summary.Spawners) {
      std::cout << "    " << Spawner << " ->";
      for (const auto &Name : Spawned) {
        std::cout << " " << Name;
      }
      std::cout << "\n";
    }
  }
}

void writeSurveySummaryJson(JsonWriter &Writer, const GameData &Data,
                            const rogue::query::SurveySummary &Summary) {
  auto WriteCount = [&Writer](const rogue::query::CountSummary &Count) {
    Writer.Key("mean");
    Writer.Double(Count.Mean);
    Writer.Key("min");
    Writer.Uint(Count.Min);
    Writer.Key("max");
    Writer.Uint(Count.Max);
  };
  auto WriteItems = [&](const char *Key,
                        const std::map<rogue::ItemProtoId,
                                       rogue::query::CountSummary> &Items) {
    Writer.Key(Key);
    Writer.StartArray();
    for (const auto &[Id, Count] : Items) {
      Writer.StartObject();
      writeString(Writer, "name", Data.ItemDb.getItemProto(Id).Name);
      WriteCount(Count);
      Writer.EndObject();
    }
    Writer.EndArray();
  };
  Writer.StartObject();
  Writer.Key("entities");
  Writer.StartArray();
  for (const auto &[Name, Count] : Summary.Entities) {
    Writer.StartObject();
    writeString(Writer, "name", Name);
    writeString(Writer, "kind", getKindName(Summary.Kinds.at(Name)));
    WriteCount(Count);
    Writer.EndObject();
  }
  Writer.EndArray();
  WriteItems("container_items", Summary.ContainerItems);
  WriteItems("creature_items", Summary.CreatureItems);
  WriteItems("breakable_items", Summary.BreakableItems);
  Writer.Key("spawners");
  Writer.StartArray();
  for (const auto &[Spawner, Spawned] : Summary.Spawners) {
    Writer.StartObject();
    writeString(Writer, "name", Spawner);
    Writer.Key("spawns");
    Writer.StartArray();
    for (const auto &Name : Spawned) {
      Writer.String(Name.c_str());
    }
    Writer.EndArray();
    Writer.EndObject();
  }
  Writer.EndArray();
  Writer.EndObject();
}

constexpr const char *SurveyAssumption =
    "Every container is opened and every creature killed. Breakables (health "
    "but no AI: trees, rubble, cocoons) are counted apart, every one broken. "
    "Entities spawned during play, e.g. hatchlings, and their loot are not "
    "counted.";

/// Surveys dungeons with the game's level generator
class Surveyor {
public:
  explicit Surveyor(GameData &Data)
      : Data(Data), Crafter(Data.ItemDb),
        Ctx{Hub,          Data.ItemDb,     Data.EntityDb,
            Data.LevelDb, Data.CraftingDb, Crafter} {}

  rogue::query::DungeonSurvey survey(const std::string &DungeonId,
                                     unsigned Runs, unsigned Seed) {
    // A generated floor that fails is generated again, as in the game, and
    // the failed map is written to std::cerr; count the retries instead
    std::stringstream GeneratorLog;
    auto *const CerrBuf = std::cerr.rdbuf(GeneratorLog.rdbuf());
    std::optional<rogue::query::DungeonSurvey> Survey;
    try {
      // The level configs are checked against the schemas in "schemas" of
      // the directory given to the loader
      Survey = rogue::query::surveyDungeon(
          Ctx, Data.Paths.SchemaDir.parent_path(), DungeonId, Runs, Seed);
    } catch (...) {
      std::cerr.rdbuf(CerrBuf);
      throw;
    }
    std::cerr.rdbuf(CerrBuf);
    for (std::string Line; std::getline(GeneratorLog, Line);) {
      Retries += Line.rfind("Retries: ", 0) == 0 ? 1 : 0;
    }
    return *Survey;
  }

  /// Floors generated again after a failed attempt, over all surveys
  unsigned getRetries() const { return Retries; }

private:
  GameData &Data;
  rogue::EventHub Hub;
  rogue::CraftingHandler Crafter;
  const rogue::GameContext Ctx;
  unsigned Retries = 0;
};

void printRetries(unsigned Retries) {
  if (Retries > 0) {
    std::cout << Retries << " generated floors failed and were generated "
              << "again, as the game does\n";
  }
}

int runFloors(GameData &Data, const std::vector<std::string> &Positional,
              unsigned Seed, bool Json) {
  expectArguments(Positional, 1, 2);
  const auto &DungeonId = Positional.at(1);
  const auto Runs = getCount(Positional, 2, 100);
  Surveyor Surv(Data);
  const auto Survey = Surv.survey(DungeonId, Runs, Seed);
  const auto Retries = Surv.getRetries();

  if (!Json) {
    std::cout << Data.LevelDb.getDungeon(DungeonId).DisplayName << " ("
              << DungeonId << "): " << Runs << " runs, first seed " << Seed
              << "\n"
              << SurveyAssumption << "\n";
    printRetries(Retries);
    for (std::size_t Floor = 0; Floor < Survey.Floors.size(); ++Floor) {
      std::cout << "\nFloor " << Floor + 1 << " of " << Survey.Floors.size()
                << "\n";
      printSurveySummary(Data, Survey.Floors.at(Floor));
    }
    if (Survey.Floors.size() > 1) {
      std::cout << "\nWhole run\n";
      printSurveySummary(Data, Survey.Run);
    }
    return 0;
  }

  rapidjson::OStreamWrapper OSW(std::cout);
  JsonWriter Writer(OSW);
  Writer.StartObject();
  writeString(Writer, "dungeon", DungeonId);
  Writer.Key("runs");
  Writer.Uint(Runs);
  Writer.Key("first_seed");
  Writer.Uint(Seed);
  writeString(Writer, "assumption", SurveyAssumption);
  Writer.Key("floor_retries");
  Writer.Uint(Retries);
  Writer.Key("floors");
  Writer.StartArray();
  for (const auto &Floor : Survey.Floors) {
    writeSurveySummaryJson(Writer, Data, Floor);
  }
  Writer.EndArray();
  Writer.Key("run");
  writeSurveySummaryJson(Writer, Data, Survey.Run);
  Writer.EndObject();
  std::cout << std::endl;
  return 0;
}

// recipe ---------------------------------------------------------------------

int runRecipe(GameData &Data, const Arguments &Args, unsigned Seed) {
  const auto &Positional = Args.Positional;
  const auto Json = Args.Json;
  expectArguments(Positional, 1, 2);
  const auto &RecipeName = Positional.at(1);
  const auto RecipeId = Data.CraftingDb.getRecipeId(RecipeName);
  const auto Runs = getCount(Positional, 2, 20);

  // Materials are what the entities' loot tables can drop
  rogue::query::CraftChoice Choice;
  Choice.Dropped = rogue::query::getDroppedItems(Data.ItemDb, Data.EntityDb);
  for (const auto &Name : Args.Craft) {
    Choice.Craft.insert(Data.ItemDb.getItemId(Name));
  }
  Choice.CraftAll = Args.CraftAll;
  const auto Cost =
      rogue::query::getRecipeCost(Data.CraftingDb, RecipeId, Choice);

  // What a run of each dungeon yields
  Surveyor Surv(Data);
  std::map<std::string, std::map<rogue::ItemProtoId, double>> PerRun;
  for (const auto &[DungeonId, Info] : Data.LevelDb.getDungeons()) {
    PerRun[DungeonId] = rogue::query::getItemsPerRun(
        Surv.survey(DungeonId, Runs, Seed).Run, Args.Breakables);
  }
  auto GetPerRun = [&PerRun](const std::string &Dungeon,
                             rogue::ItemProtoId Id) {
    const auto &Items = PerRun.at(Dungeon);
    const auto It = Items.find(Id);
    return It == Items.end() ? 0.0 : It->second;
  };
  auto ItemName = [&Data](rogue::ItemProtoId Id) {
    return Data.ItemDb.getItemProto(Id).Name;
  };
  auto RecipeNameOf = [&Data](rogue::CraftingRecipeId Id) {
    return Data.CraftingDb.getRecipe(Id).getName();
  };
  // Runs of one dungeon that gather every material, 0 if one is missing
  std::vector<std::pair<std::string, double>> RunsForAll;
  for (const auto &[Dungeon, Items] : PerRun) {
    double Needed = 0.0;
    for (const auto &[Id, Count] : Cost.Materials) {
      const auto Yield = GetPerRun(Dungeon, Id);
      if (Yield == 0.0) {
        Needed = 0.0;
        break;
      }
      Needed = std::max(Needed, Count / Yield);
    }
    if (Needed > 0.0) {
      RunsForAll.emplace_back(Dungeon, Needed);
    }
  }
  std::stable_sort(
      RunsForAll.begin(), RunsForAll.end(),
      [](const auto &Lhs, const auto &Rhs) { return Lhs.second < Rhs.second; });

  if (!Json) {
    std::cout << RecipeName << ": crafted once, " << Runs
              << " runs of each dungeon, first seed " << Seed << "\n"
              << SurveyAssumption << "\n"
              << (Args.Breakables
                      ? "The yields count the breakables.\n"
                      : "The yields leave out the breakables, --breakables "
                        "counts them.\n");
    printRetries(Surv.getRetries());
    std::cout << "\nCrafts\n";
    for (const auto &[Id, Count] : Cost.Crafts) {
      std::cout << "  " << std::left << std::setw(32) << RecipeNameOf(Id)
                << std::right << std::setw(4) << Count << "\n";
    }
    if (!Cost.Kept.empty()) {
      std::cout << "Needed on hand, given back:";
      for (const auto Id : Cost.Kept) {
        std::cout << " " << ItemName(Id);
      }
      std::cout << "\n";
    }
    std::cout << "\n"
              << std::left << std::setw(26) << "Material" << std::right
              << std::setw(7) << "Needed" << "  " << std::left << std::setw(20)
              << "Best dungeon" << std::right << std::setw(9) << "Per run"
              << std::setw(8) << "Runs"
              << "\n";
    for (const auto &[Id, Count] : Cost.Materials) {
      std::string Best = "-";
      double BestYield = 0.0;
      for (const auto &[Dungeon, Items] : PerRun) {
        if (GetPerRun(Dungeon, Id) > BestYield) {
          BestYield = GetPerRun(Dungeon, Id);
          Best = Dungeon;
        }
      }
      std::cout << std::left << std::setw(26) << ItemName(Id) << std::right
                << std::setw(7) << Count << "  " << std::left << std::setw(20)
                << Best << std::right << std::fixed << std::setprecision(2)
                << std::setw(9) << BestYield << std::setw(8);
      if (BestYield > 0.0) {
        std::cout << std::setprecision(1) << Count / BestYield;
      } else {
        std::cout << "-";
      }
      std::cout << "\n";
    }
    for (const auto &[Id, Recipe] : Cost.AlsoCraftable) {
      std::cout << "  " << ItemName(Id) << " drops but can also be crafted ("
                << RecipeNameOf(Recipe) << "): --craft \"" << ItemName(Id)
                << "\"\n";
    }
    for (const auto Id : Cost.Unobtainable) {
      std::cout << "  " << ItemName(Id)
                << " neither drops nor is made by a recipe\n";
    }
    std::cout << "\nRuns of one dungeon for all materials:";
    if (RunsForAll.empty()) {
      std::cout << " no dungeon yields all of them";
    }
    std::cout << "\n";
    for (const auto &[Dungeon, Count] : RunsForAll) {
      std::cout << "  " << std::left << std::setw(24) << Dungeon << std::right
                << std::fixed << std::setprecision(1) << std::setw(8) << Count
                << "\n";
    }
    return 0;
  }

  rapidjson::OStreamWrapper OSW(std::cout);
  JsonWriter Writer(OSW);
  Writer.StartObject();
  writeString(Writer, "recipe", RecipeName);
  Writer.Key("runs");
  Writer.Uint(Runs);
  Writer.Key("first_seed");
  Writer.Uint(Seed);
  writeString(Writer, "assumption", SurveyAssumption);
  Writer.Key("breakables");
  Writer.Bool(Args.Breakables);
  Writer.Key("floor_retries");
  Writer.Uint(Surv.getRetries());
  Writer.Key("crafts");
  Writer.StartArray();
  for (const auto &[Id, Count] : Cost.Crafts) {
    Writer.StartObject();
    writeString(Writer, "name", RecipeNameOf(Id));
    Writer.Key("count");
    Writer.Uint(Count);
    Writer.EndObject();
  }
  Writer.EndArray();
  Writer.Key("kept");
  Writer.StartArray();
  for (const auto Id : Cost.Kept) {
    Writer.String(ItemName(Id).c_str());
  }
  Writer.EndArray();
  Writer.Key("materials");
  Writer.StartArray();
  for (const auto &[Id, Count] : Cost.Materials) {
    Writer.StartObject();
    writeString(Writer, "name", ItemName(Id));
    Writer.Key("needed");
    Writer.Uint(Count);
    Writer.Key("unobtainable");
    Writer.Bool(Cost.Unobtainable.count(Id) > 0);
    if (const auto It = Cost.AlsoCraftable.find(Id);
        It != Cost.AlsoCraftable.end()) {
      writeString(Writer, "also_crafted_by", RecipeNameOf(It->second));
    }
    Writer.Key("per_run");
    Writer.StartObject();
    for (const auto &[Dungeon, Items] : PerRun) {
      Writer.Key(Dungeon.c_str());
      Writer.Double(GetPerRun(Dungeon, Id));
    }
    Writer.EndObject();
    Writer.EndObject();
  }
  Writer.EndArray();
  Writer.Key("runs_for_all");
  Writer.StartObject();
  for (const auto &[Dungeon, Count] : RunsForAll) {
    Writer.Key(Dungeon.c_str());
    Writer.Double(Count);
  }
  Writer.EndObject();
  Writer.EndObject();
  std::cout << std::endl;
  return 0;
}

int wrappedMain(int Argc, char *Argv[]) {
  Arguments Args;
  try {
    Args = parseArguments(Argc, Argv);
  } catch (const UsageError &E) {
    std::cerr << "error: " << E.what() << "\n\n";
    printUsage(std::cerr, Argv[0]);
    return 2;
  }
  if (Args.Help) {
    printUsage(std::cout, Argv[0]);
    return 0;
  }
  if (Args.Positional.empty()) {
    printUsage(std::cerr, Argv[0]);
    return 2;
  }

  // A database given alone does not fall back to the default data, so that
  // a forgotten --data is not silently filled in
  if (!Args.Data.DataDir && !Args.Data.hasOverrides()) {
    Args.Data.DataDir = getDefaultDataDir(Argv[0]);
  }
  GameData Data(rogue::query::resolveDataPaths(Args.Data));

  const auto Seed =
      Args.Seed ? *Args.Seed : static_cast<unsigned>(std::time(nullptr));
  rogue::random::seed(Seed);

  const auto &Command = Args.Positional.at(0);
  try {
    if (Command == "items") {
      expectArguments(Args.Positional, 0, 0);
      return runItems(Data, Args.Json);
    }
    if (Command == "item") {
      return runItem(Data, Args.Positional, Args.Json);
    }
    if (Command == "create-all") {
      return runCreateAll(Data, Args.Positional, Args.Json);
    }
    if (Command == "tables") {
      expectArguments(Args.Positional, 0, 0);
      return runTables(Data, Args.Json);
    }
    if (Command == "loot") {
      return runLoot(Data, Args.Positional, Seed, Args.Json);
    }
    if (Command == "entity") {
      return runEntity(Data, Args.Positional, Seed, Args.Json);
    }
    if (Command == "users") {
      return runUsers(Data, Args.Positional, Args.Json);
    }
    if (Command == "sources") {
      return runSources(Data, Args.Positional, Seed, Args.Json);
    }
    if (Command == "floors") {
      return runFloors(Data, Args.Positional, Seed, Args.Json);
    }
    if (Command == "recipe") {
      return runRecipe(Data, Args, Seed);
    }
    throw UsageError("unknown command: " + Command);
  } catch (const UsageError &E) {
    std::cerr << "error: " << E.what() << "\n\n";
    printUsage(std::cerr, Argv[0]);
    return 2;
  }
}

} // namespace

int main(int Argc, char *Argv[]) {
  try {
    return wrappedMain(Argc, Argv);
  } catch (const std::exception &E) {
    std::cerr << "error: " << E.what() << std::endl;
    return 1;
  }
}
