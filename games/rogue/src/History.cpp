#include <rogue/Components/Buffs.h>
#include <rogue/Components/Visual.h>
#include <rogue/Event.h>
#include <rogue/History.h>
#include <rogue/Systems/DeathSystem.h>
#include <rogue/TextMarkup.h>

namespace rogue {

using markup::escape;
using markup::Tag;
using markup::tagged;

History::History(Listener OnMessage) : OnMessage(std::move(OnMessage)) {}

void History::add(std::string Markup) {
  if (OnMessage) {
    OnMessage(Markup);
  }
  if (!Messages.empty() && Messages.back().Text == Markup) {
    Messages.back().Count++;
    return;
  }
  Messages.push_back(Message{std::move(Markup)});
}

EventHistoryWriter::EventHistoryWriter(History &Hist, bool Debug)
    : Hist(Hist), Debug(Debug) {}

void EventHistoryWriter::setEventHub(EventHub *Hub) {
  EventHubConnector::setEventHub(Hub);
  subscribe(*this, &EventHistoryWriter::onEntityAttackEvent);
  subscribe(*this, &EventHistoryWriter::onEntityDiedEvent);
  subscribe(*this, &EventHistoryWriter::onBuffAppliedEvent);
  subscribe(*this, &EventHistoryWriter::onBuffApplyEffectEvent);
  subscribe(*this, &EventHistoryWriter::onRestoreHealthEvent);
  subscribe(*this, &EventHistoryWriter::onBuffExpiredEvent);
  subscribe(*this, &EventHistoryWriter::onSpawnEntityEvent);
  subscribe(*this, &EventHistoryWriter::onPlayerInfoMessageEvent);
  subscribe(*this, &EventHistoryWriter::onWarningMessageEvent);
  subscribe(*this, &EventHistoryWriter::onErrorMessageEvent);
  subscribe(*this, &EventHistoryWriter::onDebugMessageEvent);
}

void EventHistoryWriter::onEntityAttackEvent(const EntityAttackEvent &EAE) {
  if ((!EAE.isPlayerAffected() && !Debug) || !EAE.Registry) {
    return;
  }
  const auto *AttackerNC = EAE.Registry->try_get<NameComp>(EAE.Attacker);
  const auto *TargetNC = EAE.Registry->try_get<NameComp>(EAE.Target);
  if (!AttackerNC || !TargetNC) {
    return;
  }
  if (EAE.Damage) {
    if (*EAE.Damage == 0) {
      return;
    }
    Hist.add(tagged(Tag::Name, AttackerNC->Name) + " dealt " +
             markup::taggedValue(Tag::Damage, *EAE.Damage, " damage") + " to " +
             tagged(Tag::Name, TargetNC->Name));
    return;
  }
  Hist.add(tagged(Tag::Name, TargetNC->Name) + " blocked attack of " +
           tagged(Tag::Name, AttackerNC->Name));
}

void EventHistoryWriter::onEntityDiedEvent(const EntityDiedEvent &EDE) {
  if ((!EDE.isPlayerAffected() && !Debug) || !EDE.Registry) {
    return;
  }
  Hist.add(tagged(Tag::Error, "You died!"));
}

void EventHistoryWriter::onBuffAppliedEvent(const BuffAppliedEvent &BAE) {
  if ((!BAE.isPlayerAffected() && !Debug) || !BAE.Buff || !BAE.Registry) {
    return;
  }
  const auto *SrcNC = BAE.Registry->try_get<NameComp>(BAE.SrcEt);
  const auto *TargetNC = BAE.Registry->try_get<NameComp>(BAE.TargetEt);
  if (!SrcNC || !TargetNC) {
    return;
  }
  const auto BuffTag = BAE.IsCombat ? Tag::Debuff : Tag::Buff;
  Hist.add(tagged(Tag::Name, SrcNC->Name) + " applied " +
           tagged(BuffTag, BAE.Buff->getName()) + " to " +
           tagged(Tag::Name, TargetNC->Name));
}

void EventHistoryWriter::onBuffApplyEffectEvent(
    const BuffApplyEffectEvent &BAEE) {
  if ((!BAEE.isPlayerAffected() && !Debug) || !BAEE.Buff) {
    return;
  }
  const auto *NC = BAEE.Registry->try_get<NameComp>(BAEE.Entity);
  if (!NC) {
    return;
  }
  const auto BuffTag = BAEE.IsReduce ? Tag::Debuff : Tag::Buff;
  Hist.add(tagged(BuffTag, BAEE.Buff->getApplyDesc()) + " on " +
           tagged(Tag::Name, NC->Name));
}

void EventHistoryWriter::onRestoreHealthEvent(const RestoreHealthEvent &RHE) {
  if ((!RHE.isPlayerAffected() && !Debug) || !RHE.Registry) {
    return;
  }
  const auto *NC = RHE.Registry->try_get<NameComp>(RHE.Entity);
  if (!NC) {
    return;
  }
  Hist.add(tagged(Tag::Name, NC->Name) + " restored " +
           markup::taggedValue(Tag::Heal, RHE.Amount, " health") + " from " +
           tagged(Tag::Name, RHE.RestoreSource));
}

void EventHistoryWriter::onBuffExpiredEvent(const BuffExpiredEvent &BEE) {
  if ((!BEE.isPlayerAffected() && !Debug) || !BEE.Buff) {
    return;
  }
  const auto *NC = BEE.Registry->try_get<NameComp>(BEE.Entity);
  if (!NC) {
    return;
  }
  Hist.add("Buff " + tagged(Tag::Effect, BEE.Buff->getName()) + " expired on " +
           tagged(Tag::Name, NC->Name));
}

void EventHistoryWriter::onSpawnEntityEvent(const SpawnEntityEvent &SEE) {
  const auto *NC = SEE.Registry->try_get<NameComp>(SEE.Entity);
  if (!NC) {
    return;
  }
  Hist.add("A " + tagged(Tag::Name, NC->Name) + " appeared");
}

void EventHistoryWriter::onPlayerInfoMessageEvent(
    const PlayerInfoMessageEvent &PIME) {
  // Messages are tagged, their senders escape or tag names from the data
  Hist.add(PIME.Message.str());
}

void EventHistoryWriter::onWarningMessageEvent(const WarningMessageEvent &WME) {
  Hist.add(tagged(Tag::Warning, "Warning: " + WME.Message.str()));
}

void EventHistoryWriter::onErrorMessageEvent(const ErrorMessageEvent &ErrEv) {
  Hist.add(tagged(Tag::Error, "Error: " + ErrEv.Message.str()));
}

void EventHistoryWriter::onDebugMessageEvent(const DebugMessageEvent &DbgEv) {
  Hist.add(tagged(Tag::Debug, "Debug: " + DbgEv.Message.str()));
}

} // namespace rogue
