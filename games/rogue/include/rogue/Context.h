#ifndef ROGUE_CONTEXT_H
#define ROGUE_CONTEXT_H

#include <entt/entt.hpp>
#include <stdexcept>
#include <string>
#include <type_traits>

namespace rogue {
class EventHub;
class ItemDatabase;
class EntityDatabase;
class LevelDatabase;
class CraftingDatabase;
class CraftingHandler;
} // namespace rogue

namespace rogue {

/// Services, like the databases and the event hub, are stored in the context
/// of a registry, one entry per service. Code that needs a service asks for
/// exactly that one, so tests only register what the code under test uses.
///
/// Read-only services are registered and requested as const:
///   setService<const ItemDatabase>(Reg, ItemDb);
///   const auto &ItemDb = getService<const ItemDatabase>(Reg);
/// A const service can also be requested from one that was registered as
/// mutable, e.g. getService<const EventHub>().

/// Registers \p Service in the context of \p Reg, replacing a service of the
/// same type. The registry only stores a pointer, the caller keeps the service
/// alive as long as the registry uses it.
template <typename T> void setService(entt::registry &Reg, T &Service) {
  Reg.ctx().insert_or_assign<T *>(&Service);
}

/// Returns the service of type \p T or nullptr if \p Reg has none
template <typename T> T *findService(const entt::registry &Reg) {
  if (auto *const *Ptr = Reg.ctx().find<T *>()) {
    return *Ptr;
  }
  if constexpr (std::is_const_v<T>) {
    return findService<std::remove_const_t<T>>(Reg);
  }
  return nullptr;
}

/// Returns the service of type \p T, throws if \p Reg has none
template <typename T> T &getService(const entt::registry &Reg) {
  if (auto *Service = findService<T>(Reg)) {
    return *Service;
  }
  throw std::out_of_range("Missing service in registry context: " +
                          std::string(entt::type_id<T>().name()));
}

/// The services of a running game, owned by the game or a tool
struct GameContext {
  EventHub &EvHub;
  ItemDatabase &ItemDb;
  EntityDatabase &EntityDb;
  LevelDatabase &LevelDb;
  CraftingDatabase &CraftingDb;
  CraftingHandler &Crafter;

  /// Registers every service in the context of \p Reg, the databases and the
  /// crafting handler as read-only
  void install(entt::registry &Reg) const;
};

} // namespace rogue

#endif // #ifndef ROGUE_CONTEXT_H
