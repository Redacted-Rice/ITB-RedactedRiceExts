#include "stdafx.h"
#include "resolve.h"
#include "../../bind/binding_status.h"
#include "../common/anchors/null_resource_anchor.h"
#include "../common/string_ctor.h"
#include "../../internal/scan/exe_scan.h"
#include "../../../process.h"
#include "../../internal/invoke/guarded_invoke.h"
#include "../../internal/invoke/invoke_error.h"
#include "../../../log.h"

#include <cstdint>
#include <sstream>
#include <string>

namespace dynamic::lookup_resource_ptr {

namespace {

namespace x86 = dynamic::scan::x86;

// Tries to pull out the map storing all the resources from the code
// Looks for the map address being passed to the lookup function by the
// higher wrapper fn that also references the null resource string
uintptr_t discover_map_context(uintptr_t initAddr, uintptr_t resolverAddr, uintptr_t imageBase) {
	ExeImageInfo exe{};
	if (!get_exe_image_info(exe)) {
		return 0;
	}
	RvaRange scan{};
	if (!exe_clip_section_span(exe, ExePeSection::Text, exe_va_to_rva(exe, initAddr),
	        dynamic::common::string_ctor::kInitTextScanBytes, &scan)) {
		return 0;
	}
	const uintptr_t scanStart = exe_rva_to_va(exe, scan.begin);
	const size_t scanSpan = scan.span();
	for (size_t off = 0; off + x86::kNearCallSize <= scanSpan; ++off) {
		const uintptr_t at = scanStart + off;
		const uintptr_t target = call_target_at(at);
		if (target == 0 || !same_code_addr(target, resolverAddr, imageBase)) {
			continue;
		}
		// ECX for lookup: B9 imm32 immediately before call to resolver (GOG: B9 70 08 8D 00 E8 … -> map ctx).
		uint8_t b9 = 0;
		if (!read_u8(at - x86::kMovEcxImm32InsnSize, b9) || b9 != x86::kOpMovEcxImm32) {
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

struct LookupInvokeCtx {
	uintptr_t lookupFn = 0;
	uintptr_t mapCtx = 0;
	const char* path = nullptr;
	std::uintptr_t ctorFn = 0;
};

void* invoke_lookup_by_path(void* userData) {
	auto* ctx = static_cast<LookupInvokeCtx*>(userData);
	return dynamic::common::string_ctor::call_thiscall_string_18(
		ctx->lookupFn, reinterpret_cast<void*>(ctx->mapCtx), ctx->ctorFn, ctx->path);
}

// Tries to discover the address of all our needed stuff
bool discover_sites(Sites& out, DiscoveryError& err) {
	auto& nullAnchor = dynamic::common::null_resource_anchor::NullResourceAnchor::instance();
	if (!nullAnchor.is_bound()) {
		discovery_error_set(err, DiscoveryStage::Validate, "null_resource_anchor_not_bound");
		return false;
	}
	const dynamic::common::null_resource_anchor::Anchor anchor =
		nullAnchor.get_anchor();
	if (!anchor.ok) {
		discovery_error_set(err, DiscoveryStage::Validate, "null_resource_anchor_not_bound");
		return false;
	}
	if (!is_readable(anchor.resolverFn, 16)) {
		discovery_error_set(err, DiscoveryStage::Validate, "routine_not_readable");
		return false;
	}

	const uintptr_t mapCtx = discover_map_context(anchor.initFn, anchor.resolverFn, anchor.imageBase);
	if (mapCtx == 0) {
		discovery_error_set(err, DiscoveryStage::Validate, "map_context_not_found");
		return false;
	}

	out.lookupFn = anchor.resolverFn;
	out.initAddr = anchor.initFn;
	out.mapContext = mapCtx;
	return true;
}

uintptr_t invoke_by_path(const char* path, uintptr_t lookupFn, uintptr_t mapCtx) {
	dynamic::clear_invoke_state();
	if (!path) {
		dynamic::set_invoke_error("null_path");
		return 0;
	}
	if (lookupFn == 0 || !is_readable(lookupFn, 1)) {
		dynamic::set_invoke_error("bad_lookup_fn");
		return 0;
	}
	if (mapCtx == 0) {
		dynamic::set_invoke_error("missing_map_context");
		return 0;
	}
	auto& stringCtor = dynamic::common::string_ctor::StringCtor::instance();
	if (!stringCtor.is_bound() || !is_readable(stringCtor.fn(), 1)) {
		dynamic::set_invoke_error("bad_string_assign");
		return 0;
	}
	if (!map_context_ok(mapCtx)) {
		dynamic::set_invoke_error("map_not_readable");
		return 0;
	}

	LookupInvokeCtx ctx{ lookupFn, mapCtx, path, stringCtor.fn() };
	const void* result = dynamic::guarded_invoke(invoke_lookup_by_path, &ctx);
	if (result == nullptr) {
		if (!dynamic::invoke_last_error()) {
			dynamic::set_invoke_error("invoke_failed");
		}
		return 0;
	}
	const uintptr_t addr = reinterpret_cast<uintptr_t>(result);
	if (addr == 0) {
		dynamic::set_invoke_error("not_in_cache");
	}
	return addr;
}

} // namespace

LookupResourcePtr& LookupResourcePtr::instance() {
	static LookupResourcePtr g_lookup;
	return g_lookup;
}

void LookupResourcePtr::reset() {
	sites_ = {};
	bound_ = false;
}

void LookupResourcePtr::bind(dynamic::BindingReport& report, lua_State* /*L*/) {
	if (bound_) {
		return;
	}
	if (!dynamic::common::string_ctor::StringCtor::instance().is_bound()) {
		report.add_failure("lookup_resource_ptr", DiscoveryStage::Validate, "string_ctor_not_bound",
			"common string ctor was not bound");
		return;
	}
	Sites sites{};
	DiscoveryError discoverErr{};
	if (!discover_sites(sites, discoverErr)) {
		report.add_failure("lookup_resource_ptr", discoverErr.stage, discoverErr.code, discoverErr.detail);
		return;
	}
	sites_ = sites;
	bound_ = true;
}

bool LookupResourcePtr::is_bound() const {
	return bound_;
}

const Sites* LookupResourcePtr::sites() const {
	return bound_ ? &sites_ : nullptr;
}

void LookupResourcePtr::log_bound_sites(lua_State* L) const {
	const Sites* sites = this->sites();
	if (!sites) {
		return;
	}
	const std::string msg = std::string("[ResourceLookup] bound lookup=") + std::to_string(sites->lookupFn)
		+ " init=" + std::to_string(sites->initAddr)
		+ " map=" + std::to_string(sites->mapContext)
		+ " assign=" + std::to_string(dynamic::common::string_ctor::StringCtor::instance().fn());
	log(L, msg);
}

uintptr_t by_path(lua_State* L, const char* path) {
	const Sites* sites = LookupResourcePtr::instance().sites();
	if (!sites) {
		dynamic::set_invoke_error("not_bound");
		return 0;
	}

	const uintptr_t addr = invoke_by_path(
		path,
		sites->lookupFn,
		sites->mapContext);
	if (addr != 0) {
		return addr;
	}
	if (!dynamic::invoke_last_error()) {
		dynamic::set_invoke_error("not_in_cache");
	}
	if (L) {
		std::ostringstream summary;
		summary << "[ResourceLookup] lookup failed path=" << (path ? path : "(null)")
			<< " err=" << (dynamic::invoke_last_error() ? dynamic::invoke_last_error() : "not_in_cache");
		log(L, summary.str());
	}
	return 0;
}

} // namespace dynamic::lookup_resource_ptr