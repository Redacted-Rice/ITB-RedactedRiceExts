#include "stdafx.h"
#include "string_ctor.h"
#include "anchors/null_resource_anchor.h"
#include "../exe_scan.h"
#include "../../log.h"

#include <string>

namespace dynamic::common::string_ctor {

namespace {

using StringCtorFromCstr = void(__thiscall*)(void* self, const char* cstr);
using ThiscallInt1 = void(__thiscall*)(void* self, int arg);

std::uintptr_t g_ctorFn = 0;
bool g_bound = false;

constexpr size_t kInitScan = 0x600;

uintptr_t discover_string_assign_from_init(uintptr_t initAddr, uintptr_t resolverAddr, uintptr_t imageBase) {
	size_t resolverOff = static_cast<size_t>(-1);
	for (size_t off = 0; off + 5 <= kInitScan; ++off) {
		if (is_near_call_to(initAddr + off, resolverAddr, imageBase)) {
			resolverOff = off;
			break;
		}
	}
	if (resolverOff == static_cast<size_t>(-1)) {
		return 0;
	}
	// Walk init backward from the resolver call. First other E8 is string assign (FUN_00407e70 on GOG).
	for (size_t off = resolverOff; off > 0; --off) {
		const uintptr_t at = initAddr + off - 1;
		uint8_t op = 0;
		if (!read_u8(at, op) || op != 0xE8) {
			continue;
		}
		const uintptr_t target = call_target_at(at);
		if (target != 0 && !same_code_addr(target, resolverAddr, imageBase)) {
			return target;
		}
	}
	return 0;
}

bool discover_ctor_va(std::uintptr_t& outCtorFn, DiscoveryError& err) {
	outCtorFn = 0;

	if (!null_resource_anchor::is_bound()) {
		discovery_error_set(err, DiscoveryStage::Validate, "null_resource_anchor_not_bound");
		return false;
	}
	const null_resource_anchor::Anchor anchor = null_resource_anchor::get_anchor();
	if (!anchor.ok) {
		discovery_error_set(err, DiscoveryStage::Validate, "null_resource_anchor_not_bound");
		return false;
	}

	const uintptr_t stringAssign =
		discover_string_assign_from_init(anchor.initFn, anchor.resolverFn, anchor.imageBase);
	if (stringAssign == 0) {
		discovery_error_set(err, DiscoveryStage::Validate, "string_assign_not_found");
		return false;
	}
	if (!is_readable(anchor.resolverFn, 16) || !is_readable(stringAssign, 16)) {
		discovery_error_set(err, DiscoveryStage::Validate, "routine_not_readable");
		return false;
	}

	outCtorFn = stringAssign;
	return true;
}

} // namespace

void reset() {
	g_ctorFn = 0;
	g_bound = false;
}

void bind(dynamic::BindingReport& report, lua_State* /*L*/) {
	if (g_bound) {
		return;
	}
	if (!null_resource_anchor::is_bound()) {
		report.add_failure("common_string_ctor", "not_bound: null resource anchor was not bound");
		return;
	}

	DiscoveryError step{};
	std::uintptr_t ctorFn = 0;
	if (!discover_ctor_va(ctorFn, step)) {
		report.add_failure("common_string_ctor", step.stage, step.code, step.detail);
		return;
	}

	g_ctorFn = ctorFn;
	g_bound = true;
}

bool is_bound() {
	return g_bound;
}

void log_bound_sites(lua_State* L) {
	if (!g_bound || !L) {
		return;
	}
	const std::string msg = std::string("[CommonStringCtor] bound ctor=") + std::to_string(g_ctorFn);
	log(L, msg);
}

std::uintptr_t fn() {
	return g_bound ? g_ctorFn : 0;
}

void from_cstr(const std::uintptr_t ctorFn, void* stackBuffer, const char* cstr) {
	reinterpret_cast<StringCtorFromCstr>(ctorFn)(stackBuffer, cstr);
}

void from_cstr_bound(void* stackBuffer, const char* cstr) {
	from_cstr(fn(), stackBuffer, cstr);
}

void invoke_thiscall_1_with_cstr_on_stack(const std::uintptr_t ctorFn, const std::uintptr_t callFn, void* self,
	const char* cstr) {
	alignas(4) std::uint8_t buf[kStackBytes]{};
	from_cstr(ctorFn, buf, cstr);
	reinterpret_cast<ThiscallInt1>(callFn)(self, 1);
}

} // namespace dynamic::common::string_ctor
