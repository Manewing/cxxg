/// rogue_query: answers questions about Rogue's game data from the command
/// line. The queries live in the library (rogue/Query/), this file only reads
/// the arguments and prints the results as text or JSON.

#include <ctime>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <optional>
#include <rapidjson/ostreamwrapper.h>
#include <rapidjson/prettywriter.h>
#include <rogue/ItemDatabase.h>
#include <rogue/ItemEffect.h>
#include <rogue/Query/DataPaths.h>
#include <rogue/Query/GameData.h>
#include <rogue/Query/LootStatistics.h>
#include <rogue/Random.h>
#include <rogue/TextMarkup.h>
#include <rogue/UI/Item.h>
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
              << " items\n\n"
              << std::left << std::setw(32) << "Item" << std::right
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
    return 0;
  }

  rapidjson::OStreamWrapper OSW(std::cout);
  JsonWriter Writer(OSW);
  Writer.StartObject();
  writeString(Writer, "table", TableName);
  Writer.Key("seed");
  Writer.Uint(Seed);
  Writer.Key("rolls");
  Writer.Uint(Stats.Rolls);
  Writer.Key("total");
  Writer.Uint(Stats.Total);
  Writer.Key("items");
  Writer.StartArray();
  for (const auto &ItemStats : Stats.Items) {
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
  Writer.EndArray();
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
  const GameData Data(rogue::query::resolveDataPaths(Args.Data));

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
