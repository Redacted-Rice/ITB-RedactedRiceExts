#include "stdafx.h"
#include "null_resource_anchor.h"
#include "../exe_scan.h"

#include <string>
#include <unordered_set>
#include <vector>

namespace dynamic::common::null_resource_anchor {

namespace {

// Primary anchor for searching for the function and data. Everything
// else is determiend based on this address and pattern matching
constexpr const char* kNullResourceNeedle = "nullResource.png";
constexpr size_t kFuncScan = 0x900;

std::vector<uintptr_t> unique_function_starts(const ExeImageInfo& exe, const std::vector<uintptr_t>& stringAddrs) {
	std::unordered_set<uintptr_t> seen;
	std::vector<uintptr_t> out;
	for (uintptr_t strAddr : stringAddrs) {
		const auto xrefs = exe_text_imm32_va_refs(exe, static_cast<std::uint32_t>(strAddr));
		for (std::uint32_t refRva : xrefs) {
			const std::uint32_t fnRva = exe_guess_function_start_rva(exe, refRva);
			if (fnRva == 0) {
				continue;
			}
			const uintptr_t fn = exe_rva_to_va(exe, fnRva);
			if (seen.insert(fn).second) {
				out.push_back(fn);
			}
		}
	}
	return out;
}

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

	if (!exe_text_section(exe)) {
		discovery_error_set(err, DiscoveryStage::Exe, "no_text");
		return false;
	}

	const std::vector<uintptr_t> strings = exe_find_cstr_addrs(exe, kNullResourceNeedle);
	if (strings.empty()) {
		discovery_error_set(err, DiscoveryStage::String, "string_not_found", "nullResource.png");
		return false;
	}

	const std::vector<uintptr_t> funcs = unique_function_starts(exe, strings);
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