#include "stdafx.h"
#include "null_resource_anchor.h"
#include "../exe_scan.h"
#include "../xref_walk.h"

#include <string>
#include <vector>

namespace dynamic::common::null_resource_anchor {

namespace {

// Primary anchor for searching for the function and data. Everything
// else is determiend based on this address and pattern matching
constexpr const char* kNullResourceNeedle = "nullResource.png";
constexpr size_t kFuncScan = 0x900;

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

} // namespace

bool discover_init_and_resolver(const ExeImageInfo& exe, std::uintptr_t& initFn, std::uintptr_t& resolverFn,
	DiscoveryError& err) {
	initFn = 0;
	resolverFn = 0;

	std::vector<std::uintptr_t> funcs{};
	if (!dynamic::xref_walk::unique_function_vas_for_needle(exe, kNullResourceNeedle, funcs, err)) {
		return false;
	}
	if (funcs.size() != 2) {
		discovery_error_set(err, DiscoveryStage::Disambiguate, "null_resource_function_count",
		                    "xref count=" + std::to_string(funcs.size()));
		return false;
	}

	uintptr_t initAddr = 0;
	uintptr_t resolverAddr = 0;
	if (!classify_init_lookup_pair(exe, funcs[0], funcs[1], initAddr, resolverAddr)) {
		discovery_error_set(err, DiscoveryStage::Disambiguate, "ambiguous_call_graph");
		return false;
	}

	initFn = initAddr;
	resolverFn = resolverAddr;
	return true;
}

} // namespace dynamic::common::null_resource_anchor