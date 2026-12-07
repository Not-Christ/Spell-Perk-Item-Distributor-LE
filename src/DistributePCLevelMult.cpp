#include "DistributePCLevelMult.h"
#include "Distribute.h"
#include "DistributeManager.h"
#include "Hooking.h"
#include "PCLevelMultManager.h"

namespace Distribute::PlayerLeveledActor
{
	struct HandleUpdatePlayerLevel
	{
		// Verified in TESV.exe 1.9.32.0.8: ProcessLists::HandlePlayerLevelUpdate (0x007606D0)
		// Callsite 0x00760746: mov ecx, esi; call sub_6E04D0 (__thiscall)
		static inline constexpr std::uintptr_t address{ 0x00760746 };

		static void __fastcall thunk(RE::Actor* a_actor, void*)
		{
			if (const auto npc = a_actor->GetActorBase(); npc && npc->HasKeyword(processed)) {
				auto npcData = NPCData(a_actor, npc);
				Distribute(npcData, true);
				DistributeOutfits(npcData, true);
			}

			func(a_actor);
		}

		static inline void pre_hook() { logger::debug("\t\tInstalling HandleUpdatePlayerLevel hook..."); }
		static inline void post_hook() { logger::info("\t\tInstalled HandleUpdatePlayerLevel hook."); }

		static inline void(__thiscall* func)(RE::Actor*){ nullptr };
	};

	// Reset previous save/character dist. entries
	struct Revert
	{
		using Target = RE::Character;
		static inline constexpr size_t index{ 0x12 };

		static void __fastcall thunk(RE::Character* a_this, void*, RE::BGSLoadFormBuffer* a_buf)
		{
			func(a_this, a_buf);

			if (const auto npc = a_this->GetActorBase(); npc && npc->HasPCLevelMult() && npc->HasKeyword(processed)) {
				const auto pcLevelMultManager = PCLevelMult::Manager::GetSingleton();

				auto input = PCLevelMult::Input{ a_this, npc, true };
				input.playerID = pcLevelMultManager->GetOldPlayerID();

				pcLevelMultManager->ForEachDistributedEntry(input, false, [&](RE::FormType a_formType, const Set<RE::FormID>& a_formIDSet) {
					switch (a_formType) {
					case RE::FormType::Keyword:
						{
							const auto keywords = detail::set_to_vec<RE::BGSKeyword>(a_formIDSet);
							npc->RemoveKeywords(keywords);
						}
						break;
					case RE::FormType::Faction:
						{
							const auto factions = detail::set_to_vec<RE::TESFaction>(a_formIDSet);
							for (auto& factionRank : npc->actorBaseData.factions) {
								if (std::ranges::find(factions, factionRank.faction) != factions.end()) {
									factionRank.rank = -1;
								}
							}
						}
						break;
					case RE::FormType::Perk:
						{
							const auto perks = detail::set_to_vec<RE::BGSPerk>(a_formIDSet);
							npc->RemovePerks(perks);
						}
						break;
					case RE::FormType::Spell:
						{
							const auto spells = detail::set_to_vec<RE::SpellItem>(a_formIDSet);
							npc->GetSpellList()->RemoveSpells(spells);
						}
						break;
					case RE::FormType::LeveledSpell:
						{
							const auto spells = detail::set_to_vec<RE::TESLevSpell>(a_formIDSet);
							npc->GetSpellList()->RemoveLevSpells(spells);
						}
						break;
					case RE::FormType::Shout:
						{
							const auto shouts = detail::set_to_vec<RE::TESShout>(a_formIDSet);
							npc->GetSpellList()->RemoveShouts(shouts);
						}
						break;
					default:
						break;
					}
				});
			}
		}

		static inline void pre_hook() { logger::debug("\t\tInstalling Revert hook..."); }
		static inline void post_hook() { logger::info("\t\tInstalled Revert hook."); }

		static inline void(__thiscall* func)(RE::Character*, RE::BGSLoadFormBuffer*){ nullptr };
	};

	// Re-add dist entries if level is valid
	struct LoadGame
	{
		using Target = RE::Character;
		static inline constexpr size_t index{ 0xF };

		static void __fastcall thunk(RE::Character* a_this, void*, RE::BGSLoadFormBuffer* a_buf)
		{
			if (const auto npc = a_this->GetActorBase(); npc && npc->HasPCLevelMult() && npc->HasKeyword(processed)) {
				const auto pcLevelMultManager = PCLevelMult::Manager::GetSingleton();
				const auto input = PCLevelMult::Input{ a_this, npc, true };

				if (!pcLevelMultManager->FindDistributedEntry(input)) {
					auto npcData = NPCData(a_this, npc);
					Distribute(npcData, true);
				} else {
					pcLevelMultManager->ForEachDistributedEntry(input, true, [&](RE::FormType a_formType, const Set<RE::FormID>& a_formIDSet) {
						switch (a_formType) {
						case RE::FormType::Keyword:
							{
								const auto keywords = detail::set_to_vec<RE::BGSKeyword>(a_formIDSet);
								npc->AddKeywords(keywords);
							}
							break;
						case RE::FormType::Faction:
							{
								const auto factions = detail::set_to_vec<RE::TESFaction>(a_formIDSet);
								for (auto& factionRank : npc->actorBaseData.factions) {
									if (std::ranges::find(factions, factionRank.faction) != factions.end()) {
										factionRank.rank = 1;
									}
								}
							}
							break;
						case RE::FormType::Perk:
							{
								const auto perks = detail::set_to_vec<RE::BGSPerk>(a_formIDSet);
								npc->AddPerks(perks, 1);
							}
							break;
						case RE::FormType::Spell:
							{
								const auto spells = detail::set_to_vec<RE::SpellItem>(a_formIDSet);
								npc->GetSpellList()->AddSpells(spells);
							}
							break;
						case RE::FormType::LeveledSpell:
							{
								const auto spells = detail::set_to_vec<RE::TESLevSpell>(a_formIDSet);
								npc->GetSpellList()->AddLevSpells(spells);
							}
							break;
						case RE::FormType::Shout:
							{
								const auto shouts = detail::set_to_vec<RE::TESShout>(a_formIDSet);
								npc->GetSpellList()->AddShouts(shouts);
							}
							break;
						default:
							break;
						}
					});
				}
			}

			func(a_this, a_buf);
		}

		static inline void pre_hook() { logger::debug("\t\tInstalling LoadGame hook..."); }
		static inline void post_hook() { logger::info("\t\tInstalled LoadGame hook."); }

		static inline void(__thiscall* func)(RE::Character*, RE::BGSLoadFormBuffer*){ nullptr };
	};

	void Install()
	{
		stl::install_hook<HandleUpdatePlayerLevel>();

		stl::install_hook<Revert>();
		stl::install_hook<LoadGame>();

		LOG_HEADER("HOOKS");
		logger::info("Installed leveled distribution hooks");
	}
}
