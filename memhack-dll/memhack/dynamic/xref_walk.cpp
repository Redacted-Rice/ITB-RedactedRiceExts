#include "stdafx.h"
#include "xref_walk.h"
#include "exe_scan.h"

#include <string>
#include <unordered_set>

namespace dynamic::xref_walk {

namespace {

bool validate_needle_walk(const ExeImageInfo& exe, const char* needle, DiscoveryError& err) {
	if (!needle || needle[0] == '\0') {
		discovery_error_set(err, DiscoveryStage::String, "empty_needle");
		return false;
	}
	if (exe.base == 0) {
		discovery_error_set(err, DiscoveryStage::Exe, "no_exe");
		return false;
	}
	if (!exe_text_section(exe)) {
		discovery_error_set(err, DiscoveryStage::Exe, "no_text");
		return false;
	}
	return true;
}

std::vector<std::uint32_t> needle_string_rvas(const ExeImageInfo& exe, const char* needle, DiscoveryError& err) {
	const std::vector<std::uint32_t> strings = exe_find_cstr_rvas(exe, needle);
	if (strings.empty()) {
		discovery_error_set(err, DiscoveryStage::String, "string_not_found", needle);
	}
	return strings;
}

} // namespace

bool walk_string_command(const ExeImageInfo& exe, const char* needle, CommandMatchFn matchFn, void* result,
	DiscoveryError& err) {
	if (!matchFn) {
		discovery_error_set(err, DiscoveryStage::Validate, "invalid_args", "matchFn");
		return false;
	}
	if (!validate_needle_walk(exe, needle, err)) {
		return false;
	}

	const std::vector<std::uint32_t> strings = needle_string_rvas(exe, needle, err);
	if (strings.empty()) {
		return false;
	}

	WalkContext ctx{};
	ctx.exe = &exe;
	ctx.needle = needle;

	std::size_t refAttempts = 0;
	for (std::uint32_t strRva : strings) {
		const std::uint32_t strVa = static_cast<std::uint32_t>(exe.base + strRva);
		const std::vector<std::uint32_t> refs = exe_text_imm32_va_refs(exe, strVa);
		for (std::uint32_t refRva : refs) {
			++refAttempts;
			if (matchFn(ctx, strRva, refRva, result)) {
				return true;
			}
		}
	}

	discovery_error_set(err, DiscoveryStage::Disambiguate, "no_match",
	                    std::string(needle) + " refs=" + std::to_string(refAttempts));
	return false;
}

bool unique_function_vas_for_needle(const ExeImageInfo& exe, const char* needle, std::vector<std::uintptr_t>& outVas,
	DiscoveryError& err) {
	outVas.clear();
	if (!validate_needle_walk(exe, needle, err)) {
		return false;
	}

	const std::vector<std::uintptr_t> stringAddrs = exe_find_cstr_addrs(exe, needle);
	if (stringAddrs.empty()) {
		discovery_error_set(err, DiscoveryStage::String, "string_not_found", needle);
		return false;
	}

	std::unordered_set<std::uintptr_t> seen;
	for (std::uintptr_t strAddr : stringAddrs) {
		const std::vector<std::uint32_t> refs = exe_text_imm32_va_refs(exe, static_cast<std::uint32_t>(strAddr));
		for (std::uint32_t refRva : refs) {
			const std::uint32_t fnRva = exe_guess_function_start_rva(exe, refRva);
			if (fnRva == 0) {
				continue;
			}
			const std::uintptr_t fn = exe_rva_to_va(exe, fnRva);
			if (seen.insert(fn).second) {
				outVas.push_back(fn);
			}
		}
	}
	return true;
}

} // namespace dynamic::xref_walk