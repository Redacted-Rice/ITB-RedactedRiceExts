#include "stdafx.h"
#include "null_resource_anchor.h"
#include "../../../internal/scan/exe_scan.h"
#include "../../../internal/scan/xref_walk.h"
#include "../../../../process.h"
#include "../../../../log.h"

#include <string>
#include <vector>

namespace dynamic::common::null_resource_anchor {

namespace {

// Primary anchor for searching for the function and data. Everything
// else is determiend based on this address and pattern matching
constexpr const char* kNullResourceNeedle = "nullResource.png";
constexpr size_t kFuncScan = 0x900;

Anchor g_anchor{};
DiscoveryError g_lastErr{};

// We should find exactly two xrefs: classify init (calls resolver) and lookup entry (called from init).
// One calls the other which is how we can distinguish the two.
bool classify_init_lookup_pair(const ExeImageInfo& exe, uintptr_t funcA, uintptr_t funcB, uintptr_t& initAddr,
	uintptr_t& resolverAddr) {
	const std::uint32_t rvaA = exe_va_to_rva(exe, funcA);
	const std::uint32_t rvaB = exe_va_to_rva(exe, funcB);
	const bool aCallsB = exe_text_body_calls_va(exe, rvaA, kFuncScan, funcB);
	const bool bCallsA = exe_text_body_calls_va(exe, rvaB, kFuncScan, funcA);
	if (bCallsA && !aCallsB) {
		initAddr = funcB;
		resolverAddr = funcA;
		return true;
	}
	if (aCallsB && !bCallsA) {
		initAddr = funcA;
		resolverAddr = funcB;
		return true;
	}
	return false;
}

Anchor discover_into(DiscoveryError& err) {
	Anchor found{};

	ExeImageInfo exe{};
	if (!get_exe_image_info(exe)) {
		discovery_error_set(err, DiscoveryStage::Exe, "no_process");
		return found;
	}

	std::vector<std::uintptr_t> funcs{};
	if (!dynamic::xref_walk::unique_function_vas_for_needle(exe, kNullResourceNeedle, funcs, err)) {
		return found;
	}
	if (funcs.size() != 2) {
		discovery_error_set(err, DiscoveryStage::Disambiguate, "null_resource_function_count",
		                    "xref count=" + std::to_string(funcs.size()));
		return found;
	}

	uintptr_t initAddr = 0;
	uintptr_t resolverAddr = 0;
	if (!classify_init_lookup_pair(exe, funcs[0], funcs[1], initAddr, resolverAddr)) {
		discovery_error_set(err, DiscoveryStage::Disambiguate, "ambiguous_call_graph");
		return found;
	}

	found.ok = true;
	found.initFn = initAddr;
	found.resolverFn = resolverAddr;
	found.imageBase = exe.base;
	return found;
}

} // namespace

NullResourceAnchor& NullResourceAnchor::instance() {
	static NullResourceAnchor g_unit;
	return g_unit;
}

void NullResourceAnchor::reset() {
	g_anchor = {};
	g_lastErr = {};
}

bool NullResourceAnchor::is_bound() const {
	return g_anchor.ok;
}

Anchor NullResourceAnchor::get_anchor() {
	if (g_anchor.ok) {
		return g_anchor;
	}

	DiscoveryError err{};
	const Anchor found = discover_into(err);
	if (!found.ok) {
		g_lastErr = err;
		return found;
	}

	g_anchor = found;
	g_lastErr = {};
	return g_anchor;
}

void NullResourceAnchor::bind(dynamic::BindingReport& report, lua_State* /*L*/) {
	if (is_bound()) {
		return;
	}
	const Anchor anchor = this->get_anchor();
	if (!anchor.ok) {
		report.add_failure("null_resource_anchor", g_lastErr.stage, g_lastErr.code, g_lastErr.detail);
	}
}

void NullResourceAnchor::log_bound_sites(lua_State* L) const {
	if (!L || !g_anchor.ok) {
		return;
	}
	const std::string msg = std::string("[NullResourceAnchor] bound init=") + std::to_string(g_anchor.initFn)
		+ " resolver=" + std::to_string(g_anchor.resolverFn)
		+ " imageBase=" + std::to_string(g_anchor.imageBase);
	log(L, msg);
}

} // namespace dynamic::common::null_resource_anchor
