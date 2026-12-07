#include "Helpers.h"
#include "OutfitManager.h"

namespace Outfits
{
	//RE::BSEventNotifyControl Manager::ProcessEvent(const RE::TESContainerChangedEvent* event, RE::BSTEventSource<RE::TESContainerChangedEvent>*)
	//{
	//	if (event) {
	//		auto fromID = event->oldContainer;
	//		auto toID = event->newContainer;
	//		auto itemID = event->baseObj;
	//		auto count = event->itemCount;

	//		if (const auto item = RE::TESForm::LookupByID<RE::TESBoundObject>(itemID)) {
	//			if (const auto from = RE::TESForm::LookupByID<RE::TESObjectREFR>(fromID); from) {
	//				if (const auto fromActor = from->As<RE::Actor>()) {
	//					if (const auto to = RE::TESForm::LookupByID<RE::TESObjectREFR>(toID); to) {
	//						if (const auto toActor = to->As<RE::Actor>()) {
	//							logger::info("[🎒] {} took {} {} from {}", *toActor, count, *item, *fromActor);
	//						} else {
	//							logger::info("[🎒] {} put {} {} to {}", *fromActor, count, *item, *to);
	//						}
	//					} else {
	//						logger::info("[🎒] {} dropped {} {}", *fromActor, count, *item);
	//					}
	//				} else {  // from is inanimate container
	//					if (const auto to = RE::TESForm::LookupByID<RE::TESObjectREFR>(toID); to) {
	//						if (const auto toActor = to->As<RE::Actor>()) {
	//							logger::info("[🎒] {} took {} {} from {}", *toActor, count, *item, *from);
	//						} else {
	//							//logger::info("[INVENTORY] {} {} transfered from {} to {}", count, *item, *from, *to);
	//						}
	//					} else {
	//						//logger::info("[INVENTORY] {} {} removed from {}", count, *item, *from);
	//					}
	//				}
	//			} else {  // From is none
	//				if (const auto to = RE::TESForm::LookupByID<RE::TESObjectREFR>(toID); to) {
	//					if (const auto toActor = to->As<RE::Actor>()) {
	//						logger::info("[🎒] {} picked up {} {}", *toActor, count, *item);
	//					} else {
	//						//logger::info("[INVENTORY] {} {} transfered to {}", count, *item, *to);
	//					}
	//				} else {
	//					//logger::info("[INVENTORY] {} {} materialized out of nowhere and vanished without a trace.", count, *item);
	//				}
	//			}
	//		}
	//	}

	//	return RE::BSEventNotifyControl::kContinue;
	//}

	RE::NiAVObject* Manager::ProcessLoad3D(RE::Actor* actor, bool isBackgroundLoading, std::function<RE::NiAVObject*()> funcCall)
	{
		if (!isLoadingGame) {
			if (isBackgroundLoading) {
				const auto handle = actor->GetHandle();
				if (auto* tasks = SKSE::GetTaskInterface()) {
					tasks->AddTask([handle]() {
						if (const auto refrPtr = handle.get()) {
							if (auto* actorPtr = refrPtr->As<RE::Actor>()) {
								const auto manager = GetSingleton();
								if (const auto outfit = manager->ResolveWornOutfit(actorPtr, false); outfit) {
									manager->ApplyOutfit(actorPtr, outfit->distributed, true);
								}
							}
						}
					});
				}
			} else {
				if (const auto outfit = ResolveWornOutfit(actor, false); outfit) {
					ApplyOutfit(actor, outfit->distributed);
				}
			}
		}

		return funcCall();
	}

	bool Manager::ProcessResetReference(RE::Actor* actor, std::function<bool()> funcCall)
	{
		logger::info("[🧥] Recycling {}", *actor);
		RevertOutfit(actor);
		pendingReplacements.erase(actor->formID);
		processedActors.erase(actor->formID);
		return funcCall();
	}

	void Manager::ProcessResetInventory(RE::Actor* actor, std::function<void()> funcCall)
	{
		logger::info("[🧥] Resetting inventory of {}", *actor);
		if (auto npc = actor->GetActorBase(); npc) {
			if (npc->defaultOutfit) {
				if (auto worn = GetWornOutfit(actor); worn && worn->distributed) {
					auto old = npc->defaultOutfit;
					npc->defaultOutfit = worn->distributed;
					funcCall();
					npc->defaultOutfit = old;
					return;
				}
			}
		}
		funcCall();
	}

	void Manager::ProcessUpdateWornGear(RE::Actor* actor, RE::BGSOutfit* outfit, bool forceUpdate, std::function<void()> funcCall)
	{
		auto effectiveOutfit = outfit;
		bool isDefault = true;
		if (!IsSuspendedReplacement(actor)) {
			if (const auto worn = GetWornOutfit(actor); worn && worn->distributed) {
				effectiveOutfit = worn->distributed;
				isDefault = false;
			}
		}

		if (actor && !actor->HasOutfitItems(effectiveOutfit) && (!actor->IsDead() || !RE::BGSSaveLoadGame::GetSingleton()->GetChange(actor, 32))) {
			if (auto changes = actor->GetInventoryChanges(); changes) {
				auto level = actor->GetLevel();
				logger::debug("[Outfit] Initializing worn outfit {} for {}", *effectiveOutfit, *actor);
				changes->InitOutfitItems(effectiveOutfit, level);
			}
		}

		// Note: AE horse armor overlap check does not exist in Skyrim LE 1.9.32.0.8.
		logger::debug("[Outfit] Equipping {} outfit {} to {}", isDefault ? "default" : "distributed", *effectiveOutfit, *actor);
		AddWornOutfit(actor, effectiveOutfit, forceUpdate, false);
	}
}
