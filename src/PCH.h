#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <algorithm>
#include <array>
#include <cassert>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <exception>
#include <filesystem>
#include <format>
#include <functional>
#include <iomanip>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <queue>
#include <random>
#include <ranges>
#include <regex>
#include <set>
#include <shared_mutex>
#include <source_location>
#include <sstream>
#include <stack>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#include <ankerl/unordered_dense.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/spdlog.h>
#include <SimpleIni.h>

#include "RE_LE_Compat.h"

#undef ERROR
#undef MAX_PATH

#define DLLEXPORT __declspec(dllexport)

namespace logger = spdlog;

// Bridge clib_util helpers expected by upstream SPID sources onto RE_LE_Compat
namespace clib_util
{
	namespace singleton
	{
		template <class T>
		using ISingleton = REX::TSingleton<T>;
	}

	namespace hash
	{
		template <class Range>
		constexpr std::uint64_t fnv1a_64(const Range& a_range) noexcept
		{
			std::uint64_t h = 14695981039346656037ull;
			for (auto c : a_range) {
				h ^= static_cast<std::uint8_t>(c);
				h *= 1099511628211ull;
			}
			return h;
		}
	}

	namespace string
	{
		constexpr std::uint32_t const_hash(std::string_view a_str) noexcept { return REX::FNV1A_32(a_str); }
		inline bool iequals(std::string_view a, std::string_view b) noexcept { return REX::STR::IEQUALS(a, b); }
		inline bool icontains(std::string_view a, std::string_view b) noexcept
		{
			constexpr auto lower = [](unsigned char c) { return (c >= 'A' && c <= 'Z') ? static_cast<unsigned char>(c - 'A' + 'a') : c; };
			return std::ranges::search(a, b, {}, lower, lower).begin() != a.end();
		}
		inline bool is_empty(const char* a_str) noexcept { return !a_str || a_str[0] == '\0'; }
		inline bool is_empty(std::string_view a_str) noexcept { return a_str.empty(); }
		inline bool is_only_digit(std::string_view a_str) noexcept { return REX::STR::IS_ONLY_DIGIT(a_str); }
		inline bool is_only_hex(std::string_view a_str, bool a_reqPrefix = false) noexcept { return REX::STR::IS_ONLY_HEX(a_str, a_reqPrefix); }
		inline bool is_only_space(std::string_view a_str) noexcept
		{
			return std::all_of(a_str.begin(), a_str.end(), [](unsigned char c) { return std::isspace(c) != 0; });
		}
		inline void trim(std::string& a_str) { REX::STR::TRIM(a_str); }
		inline std::vector<std::string> split(std::string_view a_str, std::string_view a_delim) { return REX::STR::SPLIT(a_str, a_delim); }
		inline void replace_first_instance(std::string& a_str, std::string_view a_from, std::string_view a_to) { REX::STR::REPLACE_FIRST_INSTANCE(a_str, a_from, a_to); }
		inline std::string remove_non_alphanumeric(std::string a_str)
		{
			for (char& c : a_str) {
				if (!std::isalnum(static_cast<unsigned char>(c))) {
					c = ' ';
				}
			}
			trim(a_str);
			return a_str;
		}
		template <class T>
		inline T to_num(std::string_view a_str, bool a_hex = false)
		{
			return REX::STR::TO_NUM<T>(a_str, a_hex);
		}
		namespace literals
		{
			using REX::STR::literals::operator""_h;
		}
	}

	namespace distribution
	{
		using record = std::variant<
			std::pair<std::optional<RE::FormID>, std::optional<std::string>>,
			std::string>;

		inline record get_record(const std::string& a_str)
		{
			using FormModPair = std::pair<std::optional<RE::FormID>, std::optional<std::string>>;
			if (const auto pos = a_str.find('~'); pos != std::string::npos) {
				std::string left = a_str.substr(0, pos);
				std::string right = a_str.substr(pos + 1);
				REX::STR::TRIM(left);
				REX::STR::TRIM(right);
				std::optional<RE::FormID>  fid;
				std::optional<std::string> mod;
				if (!left.empty()) {
					fid = REX::STR::TO_NUM<RE::FormID>(left, true);
				}
				if (!right.empty()) {
					mod = std::move(right);
				}
				return FormModPair{ fid, std::move(mod) };
			}
			if (a_str.starts_with("0x") || a_str.starts_with("0X")) {
				return FormModPair{ REX::STR::TO_NUM<RE::FormID>(a_str, true), std::nullopt };
			}
			if (a_str.size() > 4) {
				const std::string_view ext = std::string_view(a_str).substr(a_str.size() - 4);
				if (REX::STR::IEQUALS(ext, ".esp") || REX::STR::IEQUALS(ext, ".esm") || REX::STR::IEQUALS(ext, ".esl")) {
					return FormModPair{ std::nullopt, a_str };
				}
			}
			return a_str;
		}
	}

	namespace ini
	{
		inline void get_value(CSimpleIniA& a_ini, std::string& a_value, const char* a_section, const char* a_key, const char* a_comment)
		{
			a_value = a_ini.GetValue(a_section, a_key, a_value.c_str());
			a_ini.SetValue(a_section, a_key, a_value.c_str(), a_comment);
		}
	}

	class RNG
	{
	public:
		RNG() : _gen(std::random_device{}()) {}
		explicit RNG(std::size_t a_seed) : _gen(static_cast<std::uint64_t>(a_seed)) {}

		double generate()
		{
			std::uniform_real_distribution<double> dist(0.0, 1.0);
			return dist(_gen);
		}

		template <class T>
		T generate(T a_min, T a_max)
		{
			if (a_min >= a_max) {
				return a_min;
			}
			std::uniform_int_distribution<std::int64_t> dist(static_cast<std::int64_t>(a_min), static_cast<std::int64_t>(a_max));
			return static_cast<T>(dist(_gen));
		}

	private:
		std::mt19937_64 _gen;
	};

	class Timer
	{
	public:
		void start() { _start = std::chrono::steady_clock::now(); }
		void end() { _end = std::chrono::steady_clock::now(); }
		[[nodiscard]] auto duration_μs() const { return std::chrono::duration_cast<std::chrono::microseconds>(_end - _start).count(); }
		[[nodiscard]] auto duration_ms() const { return std::chrono::duration_cast<std::chrono::milliseconds>(_end - _start).count(); }

	private:
		std::chrono::steady_clock::time_point _start{};
		std::chrono::steady_clock::time_point _end{};
	};
}

using namespace clib_util;
using namespace std::literals;
using namespace string::literals;
using namespace singleton;

template <class... Ts>
struct overload : Ts...
{
	using Ts::operator()...;
};
template <class... Ts>
overload(Ts...) -> overload<Ts...>;

template <class K, class D>
using Map = ankerl::unordered_dense::map<K, D>;
template <class K>
using Set = ankerl::unordered_dense::set<K>;

using Lock = RE::BSReadWriteLock;
using ReadLocker = RE::BSReadLockGuard;
using WriteLocker = RE::BSWriteLockGuard;

struct string_hash
{
	using is_transparent = void;
	using is_avalanching = void;

	[[nodiscard]] std::uint64_t operator()(std::string_view str) const noexcept
	{
		return ankerl::unordered_dense::hash<std::string_view>{}(str);
	}
};

template <class D>
using StringMap = ankerl::unordered_dense::segmented_map<std::string, D, string_hash, std::equal_to<>>;
using StringSet = ankerl::unordered_dense::segmented_set<std::string, string_hash, std::equal_to<>>;

struct case_insensitive_string_hash
{
	using is_transparent = void;

	[[nodiscard]] std::uint64_t operator()(std::string_view a_string) const noexcept
	{
		const auto foldedString = a_string | std::views::transform([](unsigned char character) {
			return static_cast<unsigned char>(std::toupper(character));
		});
		return hash::fnv1a_64(foldedString);
	}
};

struct case_insensitive_string_equal
{
	using is_transparent = void;

	[[nodiscard]] bool operator()(std::string_view a_left, std::string_view a_right) const
	{
		return string::iequals(a_left, a_right);
	}
};

using CaseInsensitiveStringSet = ankerl::unordered_dense::set<std::string, case_insensitive_string_hash, case_insensitive_string_equal>;

#define HOOK_HANDLER_ALIAS(name, functionName) \
	friend struct name;

#define HOOK_HANDLER(returnType, name, ...) \
	friend struct name;                     \
	returnType Process##name(__VA_ARGS__, std::function<returnType()> funcCall);

#define HOOK_HANDLER_EX(returnType, hookName, functionName, ...) \
	friend struct hookName;                                      \
	returnType Process##functionName(__VA_ARGS__, std::function<returnType()> funcCall);

#include "LogBuffer.h"
namespace buffered_logger = LogBuffer;

#include "Cache.h"
#include "Defs.h"
#include "LogHeader.h"
#include "Version.h"
