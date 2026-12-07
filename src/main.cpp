#include "DeathDistribution.h"
#include "DistributeManager.h"
#include "LookupConfigs.h"
#include "LookupForms.h"
#include "Outfits/OutfitManager.h"
#include "PCLevelMultManager.h"

bool shouldLookupForms{ false };
bool shouldLogErrors{ false };
bool shouldDistribute{ false };

void MessageHandler(SKSEMessagingInterface::Message* a_message)
{
	// Order matters: Death Manager and Outfit Manager register event sinks in specific order.
	Outfits::Manager::GetSingleton()->HandleMessage(a_message);

	switch (a_message->type) {
	case SKSEMessagingInterface::kMessage_PostLoad:
		{
			LOG_HEADER("DEPENDENCIES");

			const auto tweaks = ::GetModuleHandleA("po3_Tweaks.dll");
			logger::info("powerofthree's Tweaks (po3_Tweaks.dll) detected : {}", tweaks != nullptr);

			if (std::tie(shouldLookupForms, shouldLogErrors) = Distribution::INI::GetConfigs(); shouldLookupForms) {
				LOG_HEADER("HOOKS");
				Distribute::Actor::Install();
			}
		}
		break;
	case SKSEMessagingInterface::kMessage_PostPostLoad:
		{
			LOG_HEADER("MERGES");
			logger::debug("MergeMapper not applicable on Skyrim LE");
		}
		break;
	case SKSEMessagingInterface::kMessage_DataLoaded:
		{
			if (shouldDistribute = Lookup::LookupForms(); shouldDistribute) {
				Distribute::Setup();
			}

			if (shouldLogErrors) {
				const auto error = std::format("[SPID] Errors found when reading configs. Check {}.log in {} for more info\n", Version::PROJECT, SKSE::log::log_directory()->string());
				if (auto* console = RE::ConsoleLog::GetSingleton()) {
					console->Print("%s", error.c_str());
				}
			}
		}
		break;
	case SKSEMessagingInterface::kMessage_PreLoadGame:
		{
			if (shouldDistribute && a_message->data && a_message->dataLen > 0) {
				const std::string savePath{ static_cast<const char*>(a_message->data), a_message->dataLen };
				PCLevelMult::Manager::GetSingleton()->GetPlayerIDFromSave(savePath);
			}
		}
		break;
	case SKSEMessagingInterface::kMessage_NewGame:
		{
			if (shouldDistribute) {
				PCLevelMult::Manager::GetSingleton()->SetNewGameStarted();
			}
		}
		break;
	default:
		break;
	}

	DeathDistribution::Manager::GetSingleton()->HandleMessage(a_message);
}

void InitializeLog()
{
	auto path = SKSE::log::log_directory();
	if (!path) {
		return;
	}

	*path /= Version::PROJECT;
	*path += ".log"sv;
	auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);

	auto log = std::make_shared<spdlog::logger>("global log"s, std::move(sink));

	constexpr auto settingsPath = "Data\\SKSE\\Plugins\\po3_SpellPerkItemDistributor.ini";
	std::string    logLevelStr{ "info" };

	CSimpleIniA ini;
	ini.SetUnicode();
	ini.LoadFile(settingsPath);
	clib_util::ini::get_value(ini, logLevelStr, "Log", "LogLevel", ";  Log level for SPID. Valid values: trace, debug, info, warn, error, critical.\n;  Use 'debug' to enable verbose per-NPC/outfit distribution logging.");
	(void)ini.SaveFile(settingsPath);

	auto logLevel = spdlog::level::from_str(logLevelStr);
	if (logLevel == spdlog::level::off) {
		logLevel = spdlog::level::info;
	}

	log->set_level(logLevel);
	log->flush_on(logLevel);

	spdlog::set_default_logger(std::move(log));
	spdlog::set_pattern("[%H:%M:%S:%e] %v"s);

	logger::info("{} v{}", Version::PROJECT, Version::NAME);
	logger::info("Log level: {}", spdlog::level::to_string_view(logLevel));
}

extern "C" DLLEXPORT bool __cdecl SKSEPlugin_Query(const SKSEInterface* a_skse, PluginInfo* a_info)
{
	a_info->infoVersion = PluginInfo::kInfoVersion;
	a_info->name = "Spell Perk Item Distributor";
	a_info->version = Version::MAJOR;

	if (!a_skse || a_skse->isEditor) {
		return false;
	}

	// Hard rule: RUNTIME_VERSION_1_9_32_0 is 0x09200000 ((9 << 24) | (32 << 16)), NEVER 0x01090200.
	if (a_skse->runtimeVersion != SKSE::RUNTIME_LE_1_9_32_0) {
		return false;
	}

	return true;
}

extern "C" DLLEXPORT bool __cdecl SKSEPlugin_Load(const SKSEInterface* a_skse)
{
	if (!a_skse) {
		return false;
	}

	SKSE::Init(a_skse, "po3_SpellPerkItemDistributor");
	InitializeLog();

	logger::info("Game version : 1.9.32.0.8 (runtime 0x{:08X})", a_skse->runtimeVersion);

	if (!SKSE::RegisterMessagingListener(MessageHandler)) {
		logger::error("Failed to register SKSE messaging listener");
		return false;
	}

	return true;
}
