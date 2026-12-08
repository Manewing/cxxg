#include <rogue/JSON.h>
#include <rogue/LevelDatabase.h>

namespace rogue {

LevelDatabase LevelDatabase::load(const std::filesystem::path &LevelDbConfig,
                                  const std::filesystem::path *SchemaPath) {
  LevelDatabase DB;

  const auto BasePath = LevelDbConfig.parent_path();

  const auto SchemaPathDefault = BasePath / "schemas" / "level_db_schema.json";
  // FIXME avoid requiring schema for tests
  const auto *SchemaPathPtr = SchemaPath ? SchemaPath : &SchemaPathDefault;
  if (!SchemaPath && !std::filesystem::exists(SchemaPathDefault)) {
    SchemaPathPtr = nullptr;
  }
  auto [DocStr, Doc] = loadJSON(LevelDbConfig, SchemaPathPtr);

  for (const auto &[K, V] : Doc["dungeons"].GetObject()) {
    DungeonInfo Info;
    Info.DisplayName = V["display_name"].GetString();
    Info.Description = V["description"].GetString();
    if (V.HasMember("has_boss")) {
      Info.HasBoss = V["has_boss"].GetBool();
    }
    Info.Level.WorldType = V["game_world"].GetString();
    Info.Level.LevelConfig = BasePath / V["level_config"].GetString();
    if (V.HasMember("start_unlocked")) {
      Info.StartUnlocked = V["start_unlocked"].GetBool();
    }
    if (V.HasMember("unlocks")) {
      for (const auto &UnlockJson : V["unlocks"].GetArray()) {
        Info.Unlocks[UnlockJson["type"].GetString()].insert(
            UnlockJson["id"].GetString());
      }
    }
    DB.addDungeon(K.GetString(), std::move(Info));
  }
  DB.checkDungeonUnlocks();

  return DB;
}

void LevelDatabase::addDungeon(const std::string &Id, DungeonInfo Info) {
  if (hasDungeon(Id)) {
    throw std::out_of_range("LevelDatabase: dungeon " + Id + " already exists");
  }
  DungeonsById.emplace(Id, std::move(Info));
}

bool LevelDatabase::hasDungeon(const std::string &Id) const {
  return DungeonsById.count(Id) != 0;
}

const DungeonInfo &LevelDatabase::getDungeon(const std::string &Id) const {
  auto It = DungeonsById.find(Id);
  if (It == DungeonsById.end()) {
    throw std::out_of_range("LevelDatabase: no dungeon " + Id);
  }
  return It->second;
}

const std::map<std::string, DungeonInfo> &LevelDatabase::getDungeons() const {
  return DungeonsById;
}

UnlockMap
LevelDatabase::getUnlocked(const std::set<std::string> &Cleared) const {
  UnlockMap Unlocked;
  for (const auto &[Id, Info] : DungeonsById) {
    if (Info.StartUnlocked) {
      Unlocked[DungeonInfo::EntranceUnlock].insert(Id);
    }
  }
  for (const auto &Id : Cleared) {
    auto It = DungeonsById.find(Id);
    if (It == DungeonsById.end()) {
      continue;
    }
    for (const auto &[Kind, Ids] : It->second.Unlocks) {
      Unlocked[Kind].insert(Ids.begin(), Ids.end());
    }
  }
  return Unlocked;
}

void LevelDatabase::checkDungeonUnlocks() const {
  for (const auto &[Id, Info] : DungeonsById) {
    auto It = Info.Unlocks.find(DungeonInfo::EntranceUnlock);
    if (It == Info.Unlocks.end()) {
      continue;
    }
    for (const auto &EntranceId : It->second) {
      if (!hasDungeon(EntranceId)) {
        throw std::runtime_error("LevelDatabase: dungeon " + Id +
                                 " unlocks the entrance of unknown dungeon " +
                                 EntranceId);
      }
    }
  }
}

} // namespace rogue
