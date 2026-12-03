#include "stdafx.h"
#include "lookup_resource_ptr.h"
#include "utils.h"
#include "resource_lookup_scan.h"
#include "../log.h"
#include "../process.h"

#include <cstdint>
#include <cstring>
#include <sstream>
#include <string>
#include <unordered_set>
#include <vector>

namespace {

struct ResourceLookupContext {
	ResourceLookupSites sites{};
	bool bound = false;
};

ResourceLookupContext g_lookup{};

thread_local std::string g_lastLookupErrorStorage;
thread_local const char* g_lastLookupError = nullptr;
thread_local DWORD g_last_invoke_exception = 0;

// Primary anchor for searching for the function and data. Everything
// else is determiend based on this address and pattern matching
constexpr const char* kNullResourceNeedle = "nullResource.png";
constexpr size_t kInitScan = 0x600;
constexpr size_t kFuncScan = 0x900;

// Tries to pull out the map storing all the resources from the code
// Looks for the map address being passed to the lookup function by the
// higher wrapper fn that also references the null resource string
uintptr_t discover_map_context(uintptr_t initAddr, uintptr_t resolverAddr, uintptr_t imageBase) {
	for (size_t off = 0; off + 5 <= kInitScan; ++off) {
		const uintptr_t at = initAddr + off;
		const uintptr_t target = call_target_at(at);
		if (target == 0 || !same_code_addr(target, resolverAddr, imageBase)) {
			continue;
		}
		// ECX for lookup: B9 imm32 immediately before call to resolver (GOG: B9 70 08 8D 00 E8 … -> map ctx).
		uint8_t b9 = 0;
		if (!read_u8(at - 5, b9) || b9 != 0xB9) {
			continue;
		}
		int32_t imm = 0;
		if (!read_s32(at - 4, imm) || imm == 0) {
			continue;
		}
		return static_cast<uintptr_t>(static_cast<uint32_t>(imm));
	}
	return 0;
}

// Tries to pull out the string assing function from the code
// Walk init backward from the resolver call. First other E8 is string assign (FUN_00407e70 on GOG).
uintptr_t discover_string_assign(uintptr_t initAddr, uintptr_t resolverAddr, uintptr_t imageBase) {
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

// Find the unique functions that reference our nullResource.png string
std::vector<uintptr_t> unique_function_starts(const std::vector<uintptr_t>& stringAddrs,
	uintptr_t textStart, uintptr_t imageBase, uintptr_t textStartScan, size_t textSize) {
	std::unordered_set<uintptr_t> seen;
	std::vector<uintptr_t> out;
	for (uintptr_t strAddr : stringAddrs) {
		const uint32_t value = static_cast<uint32_t>(strAddr);
		auto xrefs = find_imm32_in_range(textStartScan, textSize, value);
		for (uintptr_t xref : xrefs) {
			const uintptr_t fn = guess_function_start(xref, textStart, imageBase);
			if (fn != 0 && seen.insert(fn).second) {
				out.push_back(fn);
			}
		}
	}
	return out;
}

// We should find exactly two xrefs: classify init (calls resolver) and lookup entry (called from init).
// One calls the other which is how we can distinguish the two.
bool classify_init_lookup_pair(uintptr_t funcA, uintptr_t funcB, uintptr_t textEnd,
	uintptr_t& initAddr, uintptr_t& resolverAddr) {
	const bool aCallsB = function_body_calls_target(funcA, kFuncScan, textEnd, funcB);
	const bool bCallsA = function_body_calls_target(funcB, kFuncScan, textEnd, funcA);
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

bool map_context_ok(uintptr_t mapCtx) {
	return mapCtx != 0 && is_readable(mapCtx, sizeof(uintptr_t));
}

// FUN_00407e70 (GoG version): void __thiscall(std::string* self, const char* cstr)
// use asm to setup the registers correctly for the call
void* invoke_resource_lookup_raw(uintptr_t lookupFn, uintptr_t assignFn, uintptr_t mapCtx, const char* path) {
	void* result = nullptr;
	const char* pathPtr = path;
	__asm {
		push ebx
		push esi
		push edi
		sub esp, 0x18
		mov ecx, esp
		push pathPtr
		mov eax, assignFn
		call eax
		mov ecx, mapCtx
		mov eax, lookupFn
		call eax
		mov result, eax
		pop edi
		pop esi
		pop ebx
	}
	return result;
}

void* invoke_resource_lookup_seh(uintptr_t lookupFn, uintptr_t assignFn, uintptr_t mapCtx, const char* path) {
	void* result = nullptr;
	g_last_invoke_exception = 0;
	__try {
		result = invoke_resource_lookup_raw(lookupFn, assignFn, mapCtx, path);
	}
	__except (EXCEPTION_EXECUTE_HANDLER) {
		g_last_invoke_exception = GetExceptionCode();
		return nullptr;
	}
	return result;
}

// TODO: think on if this is how I want to do this
// Tries multiple path/prefixes for the resource lookup
void push_path_variants(const std::string& path, std::vector<std::string>& out) {
	auto add = [&out](const std::string& p) {
		if (p.empty()) {
			return;
		}
		for (const auto& existing : out) {
			if (existing == p) {
				return;
			}
		}
		out.push_back(p);
	};

	add(path);
	if (path.rfind("img/", 0) == 0) {
		add(path.substr(4));
	} else if (path.rfind("portraits/", 0) == 0) {
		add(std::string("img/") + path);
	}
}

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

const char* lookup_last_error() {
	return g_lastLookupError;
}

// Tries to discover the address of all our needed stuff
bool discover_resource_lookup_sites(ResourceLookupSites& out, std::string& err) {
	ExeImageInfo info{};
	if (!get_exe_image_info(info)) {
		err = "no_process";
		return false;
	}

	const ExeImageSection* text = find_exe_section(info, ".text");
	if (!text) {
		err = "no_text";
		return false;
	}

	const size_t needleLen = strlen(kNullResourceNeedle);
	std::vector<uintptr_t> strings;
	const ExeImageSection* rdata = find_exe_section(info, ".rdata");
	if (rdata) {
		strings = find_string_in_range(rdata->start, rdata->virtualSize, kNullResourceNeedle, needleLen);
	}
	if (strings.empty()) {
		strings = find_string_in_range(info.base, info.size, kNullResourceNeedle, needleLen);
	}
	if (strings.empty()) {
		err = "string_not_found (nullResource.png; .rdata + full image)";
		return false;
	}

	const std::vector<uintptr_t> funcs = unique_function_starts(
		strings, text->start, info.base, text->start, text->virtualSize);
	if (funcs.size() < 2) {
		err = "too_few_functions (xref count=" + std::to_string(funcs.size()) + ")";
		return false;
	}
	if (funcs.size() > 2) {
		err = "too_many_functions (xref count=" + std::to_string(funcs.size()) + ")";
		return false;
	}

	uintptr_t initAddr = 0;
	uintptr_t resolverAddr = 0;
	if (!classify_init_lookup_pair(funcs[0], funcs[1], text->end, initAddr, resolverAddr)) {
		err = "ambiguous_call_graph";
		return false;
	}

	const uintptr_t mapCtx = discover_map_context(initAddr, resolverAddr, info.base);
	if (mapCtx == 0) {
		err = "map_context_not_found";
		return false;
	}

	const uintptr_t stringAssign = discover_string_assign(initAddr, resolverAddr, info.base);
	if (stringAssign == 0) {
		err = "string_assign_not_found";
		return false;
	}

	out.lookupFn = resolverAddr;
	out.initAddr = initAddr;
	out.mapContext = mapCtx;
	out.stringAssign = stringAssign;
	return true;
}

uintptr_t invoke_resource_lookup_by_path(const char* path, uintptr_t lookupFn, uintptr_t mapCtx, uintptr_t assignFn) {
	set_lookup_error(nullptr);
	if (!path) {
		set_lookup_error("null_path");
		return 0;
	}
	if (lookupFn == 0 || !is_readable(lookupFn, 1)) {
		set_lookup_error("bad_lookup_fn");
		return 0;
	}
	if (mapCtx == 0) {
		set_lookup_error("missing_map_context");
		return 0;
	}
	if (assignFn == 0 || !is_readable(assignFn, 1)) {
		set_lookup_error("bad_string_assign");
		return 0;
	}
	if (!map_context_ok(mapCtx)) {
		set_lookup_error("map_not_readable");
		return 0;
	}

	const void* result = invoke_resource_lookup_seh(lookupFn, assignFn, mapCtx, path);
	if (result == nullptr) {
		if (g_last_invoke_exception != 0) {
			set_lookup_error(std::string("invoke_exception_0x") + std::to_string(g_last_invoke_exception));
		} else {
			set_lookup_error("invoke_failed");
		}
		return 0;
	}
	const uintptr_t addr = reinterpret_cast<uintptr_t>(result);
	if (addr == 0) {
		set_lookup_error("not_in_cache");
	}
	return addr;
}

} // namespace

// Attempt to bind the resource lookup data
bool bind_resource_lookup(std::string& err, lua_State* L) {
	if (g_lookup.bound) {
		return true;
	}
	ResourceLookupSites sites{};
	if (!discover_resource_lookup_sites(sites, err)) {
		if (L) {
			log(L, std::string("[ResourceLookup] discover failed: ") + err);
		}
		return false;
	}
	g_lookup.sites = sites;
	g_lookup.bound = true;
	return true;
}

const ResourceLookupSites* resource_lookup_bound_sites() {
	return g_lookup.bound ? &g_lookup.sites : nullptr;
}

void resource_lookup_log_bound_sites(lua_State* L) {
	const ResourceLookupSites* sites = resource_lookup_bound_sites();
	if (!sites) {
		return;
	}
	const std::string msg = std::string("[ResourceLookup] bound lookup=") + std::to_string(sites->lookupFn)
		+ " init=" + std::to_string(sites->initAddr)
		+ " map=" + std::to_string(sites->mapContext)
		+ " assign=" + std::to_string(sites->stringAssign);
	log(L, msg);
}

uintptr_t lookup_resource_ptr_internal(lua_State* L, const char* path) {
	if (!resource_lookup_bound_sites()) {
		std::string bindErr;
		if (!bind_resource_lookup(bindErr, L)) {
			set_lookup_error(bindErr);
			if (L) {
				log(L, std::string("[ResourceLookup] bind failed: ") + bindErr);
			}
			return 0;
		}
		if (L) {
			resource_lookup_log_bound_sites(L);
		}
	}

	const ResourceLookupSites* sites = resource_lookup_bound_sites();
	if (!sites) {
		set_lookup_error("not_bound");
		return 0;
	}

	std::vector<std::string> candidates;
	push_path_variants(path, candidates);
	for (const std::string& candidate : candidates) {
		const uintptr_t addr = invoke_resource_lookup_by_path(
			candidate.c_str(),
			sites->lookupFn,
			sites->mapContext,
			sites->stringAssign);
		if (addr != 0) {
			return addr;
		}
		if (L) {
			const char* err = lookup_last_error() ? lookup_last_error() : "unknown";
			log(L, std::string("[ResourceLookup] miss candidate=") + candidate + " err=" + err);
		}
	}
	if (!lookup_last_error()) {
		set_lookup_error("not_in_cache");
	}
	if (L) {
		std::ostringstream summary;
		summary << "[ResourceLookup] lookup failed path=" << (path ? path : "(null)")
			<< " err=" << (lookup_last_error() ? lookup_last_error() : "not_in_cache");
		summary << " tried=" << candidates.size();
		log(L, summary.str());
	}
	return 0;
}