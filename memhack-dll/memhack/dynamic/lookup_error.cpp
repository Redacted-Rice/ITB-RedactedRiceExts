#include "stdafx.h"
#include "lookup_error.h"

namespace dynamic {

namespace {

thread_local std::string g_lastLookupErrorStorage;
thread_local const char* g_lastLookupError = nullptr;

} // namespace

void set_lookup_error(const char* err) {
	if (!err) {
		g_lastLookupErrorStorage.clear();
		g_lastLookupError = nullptr;
		return;
	}
	g_lastLookupErrorStorage = err;
	g_lastLookupError = g_lastLookupErrorStorage.c_str();
}

void set_lookup_error(const std::string& err) {
	g_lastLookupErrorStorage = err;
	g_lastLookupError = g_lastLookupErrorStorage.c_str();
}

void set_lookup_invoke_exception(const std::uint32_t code) {
	set_lookup_error(std::string("invoke_exception_0x") + std::to_string(code));
}

const char* lookup_last_error() {
	return g_lastLookupError;
}

} // namespace dynamic