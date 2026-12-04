#include "stdafx.h"
#include "resolve.h"
#include "../binding_status.h"
#include "../common/string_ctor.h"
#include "../exe_scan.h"
#include "../lookup_error.h"
#include "../../log.h"

#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

namespace lookup_resource_ptr {

namespace {

struct Context {
	Sites sites{};
	bool bound = false;
};

Context g_context{};

constexpr size_t kInitScan = 0x600;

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

bool map_context_ok(uintptr_t mapCtx) {
	return mapCtx != 0 && is_readable(mapCtx, sizeof(uintptr_t));
}

using ResourceLookupFn = void*(__thiscall*)(void* mapCtx);

void* invoke_raw(uintptr_t lookupFn, uintptr_t mapCtx, const char* path) {
	alignas(4) std::uint8_t strBuf[dynamic::common::string_ctor::kStackBytes]{};
	dynamic::common::string_ctor::from_cstr_bound(strBuf, path);
	return reinterpret_cast<ResourceLookupFn>(lookupFn)(reinterpret_cast<void*>(mapCtx));
}

void* invoke_seh(uintptr_t lookupFn, uintptr_t mapCtx, const char* path) {
	void* result = nullptr;
	__try {
		result = invoke_raw(lookupFn, mapCtx, path);
	}
	__except (EXCEPTION_EXECUTE_HANDLER) {
		dynamic::set_lookup_invoke_exception(static_cast<std::uint32_t>(GetExceptionCode()));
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

// Tries to discover the address of all our needed stuff
bool discover_sites(Sites& out, std::string& err) {
	if (!dynamic::common::string_ctor::is_bound()) {
		discovery_fail(err, DiscoveryStage::Validate, "string_ctor_not_bound");
		return false;
	}

	const uintptr_t initAddr = dynamic::common::string_ctor::init_fn();
	const uintptr_t resolverAddr = dynamic::common::string_ctor::resolver_fn();
	const uintptr_t imageBase = dynamic::common::string_ctor::image_base();
	if (initAddr == 0 || resolverAddr == 0 || imageBase == 0) {
		discovery_fail(err, DiscoveryStage::Validate, "null_resource_sites_missing");
		return false;
	}
	if (!is_readable(resolverAddr, 16)) {
		discovery_fail(err, DiscoveryStage::Validate, "routine_not_readable");
		return false;
	}

	const uintptr_t mapCtx = discover_map_context(initAddr, resolverAddr, imageBase);
	if (mapCtx == 0) {
		discovery_fail(err, DiscoveryStage::Validate, "map_context_not_found");
		return false;
	}

	out.lookupFn = resolverAddr;
	out.initAddr = initAddr;
	out.mapContext = mapCtx;
	return true;
}

uintptr_t invoke_by_path(const char* path, uintptr_t lookupFn, uintptr_t mapCtx) {
	dynamic::set_lookup_error(nullptr);
	if (!path) {
		dynamic::set_lookup_error("null_path");
		return 0;
	}
	if (lookupFn == 0 || !is_readable(lookupFn, 1)) {
		dynamic::set_lookup_error("bad_lookup_fn");
		return 0;
	}
	if (mapCtx == 0) {
		dynamic::set_lookup_error("missing_map_context");
		return 0;
	}
	if (!dynamic::common::string_ctor::is_bound() || !is_readable(dynamic::common::string_ctor::fn(), 1)) {
		dynamic::set_lookup_error("bad_string_assign");
		return 0;
	}
	if (!map_context_ok(mapCtx)) {
		dynamic::set_lookup_error("map_not_readable");
		return 0;
	}

	const void* result = invoke_seh(lookupFn, mapCtx, path);
	if (result == nullptr) {
		if (!dynamic::lookup_last_error()) {
			dynamic::set_lookup_error("invoke_failed");
		}
		return 0;
	}
	const uintptr_t addr = reinterpret_cast<uintptr_t>(result);
	if (addr == 0) {
		dynamic::set_lookup_error("not_in_cache");
	}
	return addr;
}

} // namespace

void bind(dynamic::BindingReport& report, lua_State* /*L*/) {
	if (g_context.bound) {
		return;
	}
	if (!dynamic::common::string_ctor::is_bound()) {
		report.add_failure("lookup_resource_ptr",
			"not_bound: common string ctor was not bound");
		return;
	}
	Sites sites{};
	std::string discoverErr;
	if (!discover_sites(sites, discoverErr)) {
		report.add_failure("lookup_resource_ptr", discoverErr);
		return;
	}
	g_context.sites = sites;
	g_context.bound = true;
}

bool is_bound() {
	return g_context.bound;
}

const Sites* bound_sites() {
	return g_context.bound ? &g_context.sites : nullptr;
}

void log_bound_sites(lua_State* L) {
	const Sites* sites = bound_sites();
	if (!sites) {
		return;
	}
	const std::string msg = std::string("[ResourceLookup] bound lookup=") + std::to_string(sites->lookupFn)
		+ " init=" + std::to_string(sites->initAddr)
		+ " map=" + std::to_string(sites->mapContext)
		+ " assign=" + std::to_string(dynamic::common::string_ctor::fn());
	log(L, msg);
}

uintptr_t by_path(lua_State* L, const char* path) {
	if (!is_bound()) {
		dynamic::set_lookup_error("not_bound");
		return 0;
	}

	const Sites* sites = bound_sites();
	if (!sites) {
		dynamic::set_lookup_error("not_bound");
		return 0;
	}

	std::vector<std::string> candidates;
	push_path_variants(path, candidates);
	for (const std::string& candidate : candidates) {
		const uintptr_t addr = invoke_by_path(
			candidate.c_str(),
			sites->lookupFn,
			sites->mapContext);
		if (addr != 0) {
			return addr;
		}
		if (L) {
			const char* err = dynamic::lookup_last_error() ? dynamic::lookup_last_error() : "unknown";
			log(L, std::string("[ResourceLookup] miss candidate=") + candidate + " err=" + err);
		}
	}
	if (!dynamic::lookup_last_error()) {
		dynamic::set_lookup_error("not_in_cache");
	}
	if (L) {
		std::ostringstream summary;
		summary << "[ResourceLookup] lookup failed path=" << (path ? path : "(null)")
			<< " err=" << (dynamic::lookup_last_error() ? dynamic::lookup_last_error() : "not_in_cache");
		summary << " tried=" << candidates.size();
		log(L, summary.str());
	}
	return 0;
}

} // namespace lookup_resource_ptr