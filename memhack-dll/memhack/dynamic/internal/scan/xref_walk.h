#ifndef DYNAMIC_XREF_WALK_H
#define DYNAMIC_XREF_WALK_H

#include "../../bind/binding_status.h"
#include "../../../process.h"

#include <cstdint>
#include <vector>

namespace dynamic::xref_walk {

struct WalkContext {
	const ExeImageInfo* exe = nullptr;
	const char* needle = nullptr;
};

using CommandMatchFn = bool (*)(const WalkContext& ctx, std::uint32_t strRva, std::uint32_t refRva, void* result);

// Try each imm32 xref to needle in .text until matchFn returns true
bool walk_string_command(const ExeImageInfo& exe, const char* needle, CommandMatchFn matchFn, void* result,
	DiscoveryError& err);

// Collect unique function entry VAs for every xref to any cstr instance of needle
bool unique_function_vas_for_needle(const ExeImageInfo& exe, const char* needle, std::vector<std::uintptr_t>& outVas,
	DiscoveryError& err);

} // namespace dynamic::xref_walk

#endif