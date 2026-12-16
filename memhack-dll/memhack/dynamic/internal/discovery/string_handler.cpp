#include "stdafx.h"
#include "string_handler.h"
#include "../scan/exe_scan.h"

#include <sstream>
#include <string>

namespace dynamic::discovery {

namespace {

struct HandlerRvaMatch {
	std::uint32_t handlerRva = 0;
};

} // namespace

bool discover_string_handler(const ExeImageInfo& exe, const char* needle, dynamic::xref_walk::CommandMatchFn matchFn,
	std::uintptr_t& outFnVa, DiscoveryError& err, lua_State* L, const char* logLabel, DiscoverLogFn logFn) {
	outFnVa = 0;
	HandlerRvaMatch match{};
	if (!dynamic::xref_walk::walk_string_command(exe, needle, matchFn, &match, err)) {
		err.detail = std::string(needle) + " " + err.detail;
		return false;
	}
	outFnVa = exe_rva_to_va(exe, match.handlerRva);
	if (logFn && L && logLabel) {
		std::ostringstream detail;
		detail << "handlerRva=0x" << std::hex << match.handlerRva;
		logFn(L, logLabel, detail.str());
	}
	return true;
}

} // namespace dynamic::discovery