#ifndef ROGUE_HISTORY_H
#define ROGUE_HISTORY_H

#include <functional>
#include <rogue/EventHub.h>
#include <string>
#include <vector>

namespace rogue {
struct DebugMessageEvent;
struct EntityAttackEvent;
struct EntityDiedEvent;
struct BuffAppliedEvent;
struct BuffApplyEffectEvent;
struct BuffExpiredEvent;
struct SpawnEntityEvent;
struct RestoreHealthEvent;
struct PlayerInfoMessageEvent;
struct WarningMessageEvent;
struct ErrorMessageEvent;
} // namespace rogue

namespace rogue {

/// The messages of the game, tagged as in TextMarkup.h. Repeated messages are
/// counted instead of added again.
class History {
public:
  struct Message {
    /// The message, tagged as in TextMarkup.h
    std::string Text;
    /// Number of times this message has been repeated
    unsigned Count = 1;
  };

  /// Called with every message that is added
  using Listener = std::function<void(const std::string &)>;

public:
  explicit History(Listener OnMessage = {});

  /// Adds a message, tagged as in TextMarkup.h
  void add(std::string Markup);

  const std::vector<Message> &getMessages() const { return Messages; }

private:
  Listener OnMessage;
  std::vector<Message> Messages;
};

class EventHistoryWriter : public EventHubConnector {
public:
  explicit EventHistoryWriter(History &Hist, bool Debug = false);
  void setEventHub(EventHub *Hub) final;

private:
  void onEntityAttackEvent(const EntityAttackEvent &EAE);
  void onEntityDiedEvent(const EntityDiedEvent &EDE);
  void onBuffAppliedEvent(const BuffAppliedEvent &BAE);
  void onBuffApplyEffectEvent(const BuffApplyEffectEvent &BAEE);
  void onRestoreHealthEvent(const RestoreHealthEvent &RHE);
  void onBuffExpiredEvent(const BuffExpiredEvent &BEE);
  void onPlayerInfoMessageEvent(const PlayerInfoMessageEvent &PIME);
  void onSpawnEntityEvent(const SpawnEntityEvent &SEE);
  void onWarningMessageEvent(const WarningMessageEvent &WarnEv);
  void onErrorMessageEvent(const ErrorMessageEvent &ErrEv);
  void onDebugMessageEvent(const DebugMessageEvent &DbgEv);

private:
  History &Hist;
  bool Debug = false;
};

} // namespace rogue

#endif // #ifndef ROGUE_HISTORY_H
