#pragma once

#include <cstdint>
#include <type_traits>

namespace stl
{
	// Vtable hook: Target must define static constexpr uintptr_t VTABLE_PRIMARY,
	// Hook must define static constexpr size_t index, static thunk, and static func.
	template <class Hook>
	void install_vfunc_hook()
	{
		if constexpr (requires { Hook::pre_hook(); }) {
			Hook::pre_hook();
		}
		const auto orig = SKSE::WriteVFunc(
			Hook::Target::VTABLE_PRIMARY,
			Hook::index,
			reinterpret_cast<std::uintptr_t>(&Hook::thunk));
		Hook::func = reinterpret_cast<decltype(Hook::func)>(orig);
		if constexpr (requires { Hook::post_hook(); }) {
			Hook::post_hook();
		}
	}

	// 5-byte relative CALL (E8 rel32) callsite hook on 32-bit TESV.exe.
	template <class Hook>
	void install_call_hook()
	{
		if constexpr (requires { Hook::pre_hook(); }) {
			Hook::pre_hook();
		}
		const auto orig = SKSE::WriteCall5(
			Hook::address,
			reinterpret_cast<std::uintptr_t>(&Hook::thunk));
		Hook::func = reinterpret_cast<decltype(Hook::func)>(orig);
		if constexpr (requires { Hook::post_hook(); }) {
			Hook::post_hook();
		}
	}

	// 4-byte immediate patch hook (e.g. `push offset fn` -> `push offset thunk`).
	template <class Hook>
	void install_imm32_hook()
	{
		if constexpr (requires { Hook::pre_hook(); }) {
			Hook::pre_hook();
		}
		const auto orig = SKSE::WriteImm32(
			Hook::address,
			reinterpret_cast<std::uintptr_t>(&Hook::thunk));
		Hook::func = reinterpret_cast<decltype(Hook::func)>(orig);
		if constexpr (requires { Hook::post_hook(); }) {
			Hook::post_hook();
		}
	}

	template <class Hook>
	void install_hook()
	{
		if constexpr (requires { typename Hook::Target; Hook::index; }) {
			install_vfunc_hook<Hook>();
		} else if constexpr (requires { Hook::is_imm32; }) {
			install_imm32_hook<Hook>();
		} else {
			install_call_hook<Hook>();
		}
	}
}
