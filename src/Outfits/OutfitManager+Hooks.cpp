#include "Hooking.h"
#include "OutfitManager.h"

namespace Outfits
{
	/// This hook performs distribution of outfits.
	struct ShouldBackgroundClone
	{
		using Target = RE::Character;
		static inline constexpr std::size_t index{ 0x6D };

		static bool __fastcall thunk(RE::Character* actor, void*)
		{
			return Manager::GetSingleton()->ProcessShouldBackgroundClone(actor, [&] { return func(actor); });
		}

		static inline void pre_hook() { logger::debug("\t\tInstalling ShouldBackgroundClone hook..."); }
		static inline void post_hook() { logger::info("\t\tInstalled ShouldBackgroundClone hook."); }

		static inline bool(__thiscall* func)(RE::Character*){ nullptr };
	};

	/// This hook applies pending outfit replacements before loading 3D model.
	struct Load3D
	{
		using Target = RE::Character;
		static inline constexpr std::size_t index{ 0x6A };

		static RE::NiAVObject* __fastcall thunk(RE::Character* actor, void*, bool a_backgroundLoading)
		{
			return Manager::GetSingleton()->ProcessLoad3D(actor, a_backgroundLoading, [&] { return func(actor, a_backgroundLoading); });
		}

		static inline void pre_hook() { logger::debug("\t\tInstalling Load3D hook..."); }
		static inline void post_hook() { logger::info("\t\tInstalled Load3D hook."); }

		static inline RE::NiAVObject*(__thiscall* func)(RE::Character*, bool){ nullptr };
	};

	/// Builds a map of initialOutfits for all NPCs (TESNPC primary vtable 0x010A5964, slot 0x13 = 0x005689A0).
	struct InitItemImpl
	{
		using Target = RE::TESNPC;
		static inline constexpr std::size_t index{ 0x13 };

		static void __fastcall thunk(RE::TESNPC* npc, void*)
		{
			Manager::GetSingleton()->ProcessInitItemImpl(npc, [&] { func(npc); });
		}

		static inline void pre_hook() { logger::debug("\t\tInstalling InitItemImpl hook..."); }
		static inline void post_hook() { logger::info("\t\tInstalled InitItemImpl hook."); }

		static inline void(__thiscall* func)(RE::TESNPC*){ nullptr };
	};

	/// Tracks NPC resurrection (Character primary vtable 0x010D16D4, LE slot 0xAA = 0x006DB0A0; SE was 0xAB).
	struct Resurrect
	{
		using Target = RE::Character;
		static inline constexpr std::size_t index{ 0xAA };

		static void __fastcall thunk(RE::Character* actor, void*, bool resetInventory, bool attach3D)
		{
			Manager::GetSingleton()->ProcessResurrect(actor, resetInventory, [&] { func(actor, resetInventory, attach3D); });
		}

		static inline void pre_hook() { logger::debug("\t\tInstalling Resurrect hook..."); }
		static inline void post_hook() { logger::info("\t\tInstalled Resurrect hook."); }

		static inline void(__thiscall* func)(RE::Character*, bool, bool){ nullptr };
	};

	/// Ensures NPCs receive distributed outfit when inventory is reset.
	/// Verified in TESV.exe 1.9.32.0.8: Character::ResetInventory (0x006BDF60), callsite 0x006BDFA5 -> sub_4DC4A0 (__thiscall).
	struct ResetInventory
	{
		static inline constexpr std::uintptr_t address{ 0x006BDFA5 };

		static void __fastcall thunk(RE::Actor* actor, void*, bool leveledOnly)
		{
			Manager::GetSingleton()->ProcessResetInventory(actor, [&] { func(actor, leveledOnly); });
		}

		static inline void pre_hook() { logger::debug("\t\tInstalling ResetInventory hook..."); }
		static inline void post_hook() { logger::info("\t\tInstalled ResetInventory hook."); }

		static inline void(__thiscall* func)(RE::Actor*, bool){ nullptr };
	};

	/// Clears outfit replacements when an actor is recycled via RecycleActor.
	/// Verified in TESV.exe 1.9.32.0.8: RecycleActor exec (0x0052FC00), callsite 0x0052FC3B -> sub_514830 (__cdecl, 8 dwords, arg4 = TESObjectREFR*).
	struct ResetReference
	{
		static inline constexpr std::uintptr_t address{ 0x0052FC3B };

		static bool __cdecl thunk(std::uint32_t a1, std::uint32_t a2, std::uint32_t a3, RE::TESObjectREFR* refr, std::uint32_t a5, std::uint32_t a6, std::uint32_t a7, std::uint32_t* a8)
		{
			if (refr) {
				if (const auto actor = refr->As<RE::Actor>(); actor) {
					return Manager::GetSingleton()->ProcessResetReference(actor, [&] { return func(a1, a2, a3, refr, a5, a6, a7, a8); });
				}
			}
			return func(a1, a2, a3, refr, a5, a6, a7, a8);
		}

		static inline void pre_hook() { logger::debug("\t\tInstalling ResetReference hook..."); }
		static inline void post_hook() { logger::info("\t\tInstalled ResetReference hook."); }

		static inline bool(__cdecl* func)(std::uint32_t, std::uint32_t, std::uint32_t, RE::TESObjectREFR*, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t*){ nullptr };
	};

	/// Detects manual Papyrus Actor::SetOutfit changes to suspend/resume SPID outfits.
	/// Verified in TESV.exe 1.9.32.0.8: RegisterActorFuncs (0x008E2AE0), 0x008E4D23: push offset sub_8DBCF0 (imm32 at 0x008E4D24).
	struct SetOutfitActor
	{
		static inline constexpr std::uintptr_t address{ 0x008E4D24 };
		static inline constexpr bool           is_imm32{ true };

		static void __cdecl thunk(void* vm, std::uint32_t stackID, RE::Actor* actor, RE::BGSOutfit* outfit, bool isSleepOutfit)
		{
			if (!outfit) {
				using PapyrusLog = void(__cdecl*)(RE::TESObjectREFR*, const char*, void*, std::uint32_t, std::uint32_t);
				reinterpret_cast<PapyrusLog>(0x008C0DE0)(actor, "Cannot set sleep or default outfit to None", vm, stackID, 2u);
				return;
			}

			auto npc = actor->GetActorBase();
			if (!npc) {
				return;
			}

			if (isSleepOutfit) {
				if (npc->sleepOutfit == outfit) {
					return;
				}
				actor->RemoveOutfitItems(npc->sleepOutfit);
				npc->SetSleepOutfit(outfit);

				actor->InitInventoryIfRequired();
				if (!actor->IsDisabled()) {
					actor->AddWornOutfit(outfit, true);
				}
			} else {
				Manager::GetSingleton()->ProcessSetOutfitActor(actor, outfit, [&] { func(vm, stackID, actor, outfit, isSleepOutfit); });
			}
		}

		static inline void pre_hook() { logger::debug("\t\tInstalling SetOutfit hook..."); }
		static inline void post_hook() { logger::info("\t\tInstalled SetOutfit hook."); }

		static inline void(__cdecl* func)(void*, std::uint32_t, RE::Actor*, RE::BGSOutfit*, bool){ nullptr };
	};

	/// Hides distributed outfit items from container/pickpocket UI.
	/// Verified in TESV.exe 1.9.32.0.8: ContainerMenu::PopulateItemList (0x0084B020), callsite 0x0084B0E3 -> sub_84A260 (__cdecl, 3 dwords).
	struct FilterInventoryItems
	{
		static inline constexpr std::uintptr_t address{ 0x0084B0E3 };

		static void __cdecl thunk(RE::ItemList* itemList, RE::InventoryChanges* invChanges, RE::NiPointer<RE::TESObjectREFR>* container)
		{
			if (container) {
				Manager::GetSingleton()->ProcessFilterInventoryItems(*container, [&] { func(itemList, invChanges, container); });
			} else {
				func(itemList, invChanges, container);
			}
		}

		static inline void pre_hook() { logger::debug("\t\tInstalling FilterInventoryItems hook..."); }
		static inline void post_hook() { logger::info("\t\tInstalled FilterInventoryItems hook."); }

		static inline void(__cdecl* func)(RE::ItemList*, RE::InventoryChanges*, RE::NiPointer<RE::TESObjectREFR>*){ nullptr };
	};

	/// Hides distributed outfit items from incremental container/pickpocket UI updates.
	/// Verified in TESV.exe 1.9.32.0.8: ContainerMenu::UpdateItemList (0x0084A710), callsite 0x0084A815 -> sub_84A380 (__cdecl, 4 dwords).
	struct FilterInventoryItems2
	{
		static inline constexpr std::uintptr_t address{ 0x0084A815 };

		static void __cdecl thunk(RE::ItemList* itemList, RE::InventoryChanges* invChanges, RE::InventoryEntryData* item, RE::NiPointer<RE::TESObjectREFR>* container)
		{
			if (container) {
				Manager::GetSingleton()->ProcessFilterInventoryItems(*container, [&] { func(itemList, invChanges, item, container); });
			} else {
				func(itemList, invChanges, item, container);
			}
		}

		static inline void pre_hook() { logger::debug("\t\tInstalling FilterInventoryItems2 hook..."); }
		static inline void post_hook() { logger::info("\t\tInstalled FilterInventoryItems2 hook."); }

		static inline void(__cdecl* func)(RE::ItemList*, RE::InventoryChanges*, RE::InventoryEntryData*, RE::NiPointer<RE::TESObjectREFR>*){ nullptr };
	};

	/// Stubs HasOutfitItems in TESNPC::UpdateWornGear (0x005636B0, callsite 0x005637D0 -> sub_4D82F0).
	struct UpdateWornGear_HasOutfitItems_stub
	{
		static inline constexpr std::uintptr_t address{ 0x005637D0 };

		static bool __fastcall thunk(RE::TESObjectREFR*, void*, RE::BGSOutfit*)
		{
			return true;
		}

		static inline void pre_hook() { logger::debug("\t\tInstalling HasOutfitItems stub..."); }
		static inline void post_hook() { logger::info("\t\tInstalled HasOutfitItems stub."); }

		static inline bool(__thiscall* func)(RE::TESObjectREFR*, RE::BGSOutfit*){ nullptr };
	};

	/// Hooks AddWornOutfit in TESNPC::UpdateWornGear (0x005636B0, callsite 0x00563834 -> sub_4DC660).
	struct UpdateWornGear_AddWornOutfit
	{
		static inline constexpr std::uintptr_t address{ 0x00563834 };

		static void __fastcall thunk(RE::Actor* actor, void*, RE::BGSOutfit* outfit, bool forceUpdate)
		{
			Manager::GetSingleton()->ProcessUpdateWornGear(actor, outfit, forceUpdate, [&] { func(actor, outfit, forceUpdate); });
		}

		static inline void pre_hook() { logger::debug("\t\tInstalling AddWornOutfit hook..."); }
		static inline void post_hook() { logger::info("\t\tInstalled AddWornOutfit hook."); }

		static inline void(__thiscall* func)(RE::Actor*, RE::BGSOutfit*, bool){ nullptr };
	};

	void Manager::InitializeHooks()
	{
		if (const auto scripts = RE::ScriptEventSourceHolder::GetSingleton()) {
			scripts->AddEventSink<RE::TESFormDeleteEvent>(this);
			logger::info("\t\tRegistered for {}.", typeid(RE::TESFormDeleteEvent).name());
			scripts->AddEventSink<RE::TESDeathEvent>(this);
			logger::info("\t\tRegistered for {}.", typeid(RE::TESDeathEvent).name());
		}

		// Cache initial outfits for all NPCs.
		stl::install_hook<InitItemImpl>();

		// Main outfit distribution hook.
		stl::install_hook<ShouldBackgroundClone>();

		// Initial equipping of distributed outfits.
		stl::install_hook<Load3D>();

		// Cases when NPC/actor outfit needs to be reset or re-initialized.
		stl::install_hook<Resurrect>();
		stl::install_hook<ResetReference>();
		stl::install_hook<ResetInventory>();

		// Papyrus handling (suspending/resuming SPID outfits).
		stl::install_hook<SetOutfitActor>();

		// Hide distributed outfit items from the inventory.
		stl::install_hook<FilterInventoryItems>();
		stl::install_hook<FilterInventoryItems2>();

		// Track attempts to keep best gear equipped.
		stl::install_hook<UpdateWornGear_HasOutfitItems_stub>();
		stl::install_hook<UpdateWornGear_AddWornOutfit>();
	}
}
