#ifndef ROGUE_TEST_EVENT_RECORDER_H
#define ROGUE_TEST_EVENT_RECORDER_H

#include <rogue/Event.h>
#include <rogue/TextMarkup.h>

#include <string>
#include <vector>

namespace rogue::test {

/// Records the messages to the player, subscribe it to the event hub:
/// `Hub.subscribe(Rec, &MessageRecorder::onPlayerInfoMessageEvent)`
class MessageRecorder {
public:
  void onPlayerInfoMessageEvent(const PlayerInfoMessageEvent &E) {
    Markups.push_back(E.Message.str());
    Messages.push_back(markup::toPlainText(E.Message.str()));
  }

  /// The messages as they are sent, tagged
  std::vector<std::string> Markups;
  /// The messages as the player reads them
  std::vector<std::string> Messages;
};

/// Records copies of the events of one type, e.g. CraftEvent:
/// `Hub.subscribe(Rec, &EventRecorder<CraftEvent>::onEvent)`
template <typename EventT> class EventRecorder {
public:
  void onEvent(const EventT &E) { Events.push_back(E); }

  std::vector<EventT> Events;
};

} // namespace rogue::test

#endif // #ifndef ROGUE_TEST_EVENT_RECORDER_H
