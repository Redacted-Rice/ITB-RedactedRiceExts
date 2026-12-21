#include "stdafx.h"
#include "string_ctor.h"
#include "anchors/null_resource_anchor.h"
#include "../../internal/scan/exe_scan.h"
#include "../../../process.h"
#include "../../../log.h"

#include <string>

namespace dynamic::common::string_ctor {

namespace {

namespace x86 = dynamic::scan::x86;

constexpr size_t kInitScan = 0x600;

uintptr_t discover_string_assign_from_init(uintptr_t initAddr, uintptr_t resolverAddr, uintptr_t imageBase) {
	ExeImageInfo exe{};
	if (!get_exe_image_info(exe)) {
		return 0;
	}
	RvaRange scan{};
	if (!exe_clip_section_span(exe, ExePeSection::Text, exe_va_to_rva(exe, initAddr),
	        static_cast<std::uint32_t>(kInitScan), &scan)) {
		return 0;
	}
	const uintptr_t scanStart = exe_rva_to_va(exe, scan.begin);
	const size_t scanSpan = scan.span();
	size_t resolverOff = static_cast<size_t>(-1);
	for (size_t off = 0; off + x86::kNearCallSize <= scanSpan; ++off) {
		if (is_near_call_to(scanStart + off, resolverAddr, imageBase)) {
			resolverOff = off;
			break;
		}
	}
	if (resolverOff == static_cast<size_t>(-1)) {
		return 0;
	}
	// Walk init backward from the resolver call. First other E8 is string assign (FUN_00407e70 on GOG).
	for (size_t off = resolverOff; off > 0; --off) {
		const uintptr_t at = scanStart + off - 1;
		if (at < scanStart) {
			break;
		}
		uint8_t op = 0;
		if (!read_u8(at, op) || op != x86::kOpNearCall) {
			continue;
		}
		const uintptr_t target = call_target_at(at);
		if (target != 0 && !same_code_addr(target, resolverAddr, imageBase)) {
			return target;
		}
	}
	return 0;
}

bool discover_ctor_va(std::uintptr_t& outCtorFn, DiscoveryError& err) {
	outCtorFn = 0;
	auto& nullAnchor = null_resource_anchor::NullResourceAnchor::instance();

	if (!nullAnchor.is_bound()) {
		discovery_error_set(err, DiscoveryStage::Validate, "null_resource_anchor_not_bound");
		return false;
	}
	const null_resource_anchor::Anchor anchor = nullAnchor.get_anchor();
	if (!anchor.ok) {
		discovery_error_set(err, DiscoveryStage::Validate, "null_resource_anchor_not_bound");
		return false;
	}

	const uintptr_t stringAssign =
		discover_string_assign_from_init(anchor.initFn, anchor.resolverFn, anchor.imageBase);
	if (stringAssign == 0) {
		discovery_error_set(err, DiscoveryStage::Validate, "string_assign_not_found");
		return false;
	}
	if (!is_readable(anchor.resolverFn, 16) || !is_readable(stringAssign, 16)) {
		discovery_error_set(err, DiscoveryStage::Validate, "routine_not_readable");
		return false;
	}

	outCtorFn = stringAssign;
	return true;
}

} // namespace

StringCtor& StringCtor::instance() {
	static StringCtor g_unit;
	return g_unit;
}

void StringCtor::reset() {
	ctorFn_ = 0;
	bound_ = false;
}

void StringCtor::bind(dynamic::BindingReport& report, lua_State* /*L*/) {
	if (bound_) {
		return;
	}
	if (!null_resource_anchor::NullResourceAnchor::instance().is_bound()) {
		report.add_failure("common_string_ctor", "not_bound: null resource anchor was not bound");
		return;
	}

	DiscoveryError step{};
	std::uintptr_t ctorFn = 0;
	if (!discover_ctor_va(ctorFn, step)) {
		report.add_failure("common_string_ctor", step.stage, step.code, step.detail);
		return;
	}

	ctorFn_ = ctorFn;
	bound_ = true;
}

bool StringCtor::is_bound() const {
	return bound_;
}

void StringCtor::log_bound_sites(lua_State* L) const {
	if (!bound_ || !L) {
		return;
	}
	const std::string msg = std::string("[CommonStringCtor] bound ctor=") + std::to_string(ctorFn_);
	log(L, msg);
}

std::uintptr_t StringCtor::fn() const {
	return bound_ ? ctorFn_ : 0;
}

void* call_thiscall_string_18(std::uintptr_t fn, void* self, std::uintptr_t ctorFn, const char* text) {
	void* result = nullptr;
	void* fnPtr = reinterpret_cast<void*>(fn);
	void* ctorPtr = reinterpret_cast<void*>(ctorFn);
	const char* textPtr = text;
	__asm {
		push esi
		push edi
		mov  esi, textPtr
		sub  esp, 24
		mov  edi, esp
		push esi
		mov  ecx, edi
		mov  eax, ctorPtr
		call eax
		mov  ecx, self
		mov  eax, fnPtr
		call eax
		mov  result, eax
		pop  edi
		pop  esi
	}
	return result;
}

std::uint8_t call_thiscall_int_string_1c(std::uintptr_t fn, void* self, std::uintptr_t ctorFn, const char* text) {
	std::uint8_t result = 0;
	void* fnPtr = reinterpret_cast<void*>(fn);
	void* ctorPtr = reinterpret_cast<void*>(ctorFn);
	const char* textPtr = text;
	__asm {
		push esi
		push edi
		mov  esi, textPtr
		sub  esp, 24
		mov  edi, esp
		push esi
		mov  ecx, edi
		mov  eax, ctorPtr
		call eax
		push 1
		mov  ecx, self
		mov  eax, fnPtr
		call eax
		mov  result, al
		pop  edi
		pop  esi
	}
	return result;
}

} // namespace dynamic::common::string_ctor

