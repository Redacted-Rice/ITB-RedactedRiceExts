#include "stdafx.h"
#include "resolve.h"
#include "../../internal/scan/exe_scan.h"
#include "../../internal/scan/xref_walk.h"
#include "../../../log.h"
#include "../../../process.h"
#include "../../../safememory.h"

#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>
#include <unordered_set>
#include <vector>

namespace dynamic::get_app {

namespace {
constexpr const char* kRunningGameNeedle = "Running Game!\n";
constexpr const char* kNoLimitNeedle = "no_limit";
constexpr std::size_t kMainLoopScan = 0x200;
constexpr std::size_t kExpectedAppMemOpsMin = 2;
constexpr std::size_t kExpectedAppMemOpsMax = 4;
constexpr std::uint32_t kOffAppGamePtr = 0x18;

struct Sites {
	std::uint32_t appSingletonRva = 0;
	std::uint32_t mainLoopFnRva = 0;
};

Sites g_sites{};
bool g_discovered = false;

void log_msg(lua_State* L, const std::string& msg) {
	if (L) {
		log(L, msg);
	}
}

const IMAGE_NT_HEADERS32* nt_headers32_local(const ExeImageInfo& exe) {
	if (!exe_rva_readable(exe, 0, sizeof(IMAGE_DOS_HEADER))) {
		return nullptr;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
	if (dos->e_magic != IMAGE_DOS_SIGNATURE) {
		return nullptr;
	}
	const std::uint32_t ntRva = static_cast<std::uint32_t>(dos->e_lfanew);
	if (!exe_rva_readable(exe, ntRva, sizeof(IMAGE_NT_HEADERS32))) {
		return nullptr;
	}
	const auto* nh = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + ntRva);
	if (nh->Signature != IMAGE_NT_SIGNATURE ||
	    nh->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC) {
		return nullptr;
	}
	return nh;
}

bool collect_highlow_reloc_rvas(const ExeImageInfo& exe, std::unordered_set<std::uint32_t>& out) {
	out.clear();
	const auto* nh = nt_headers32_local(exe);
	if (!nh) {
		return false;
	}
	const auto& dir = nh->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
	if (dir.VirtualAddress == 0 || dir.Size == 0) {
		return false;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	std::uint32_t consumed = 0;
	while (consumed + sizeof(IMAGE_BASE_RELOCATION) <= dir.Size) {
		const auto* block =
			reinterpret_cast<const IMAGE_BASE_RELOCATION*>(base + dir.VirtualAddress + consumed);
		if (block->SizeOfBlock < sizeof(IMAGE_BASE_RELOCATION)) {
			break;
		}
		const std::uint32_t count =
			(block->SizeOfBlock - sizeof(IMAGE_BASE_RELOCATION)) / sizeof(std::uint16_t);
		const auto* entries = reinterpret_cast<const std::uint16_t*>(block + 1);
		if (count > 0 && !exe_rva_readable(exe, dir.VirtualAddress + consumed + sizeof(IMAGE_BASE_RELOCATION),
		                                    count * sizeof(std::uint16_t))) {
			break;
		}
		for (std::uint32_t i = 0; i < count; ++i) {
			const std::uint16_t type = static_cast<std::uint16_t>(entries[i] >> 12);
			const std::uint16_t offset = static_cast<std::uint16_t>(entries[i] & 0x0FFF);
			if (type == IMAGE_REL_BASED_HIGHLOW) {
				out.insert(block->VirtualAddress + offset);
			}
		}
		consumed += block->SizeOfBlock;
	}
	return !out.empty();
}

bool va_in_section(const ExeImageInfo& exe, std::uintptr_t va, const char* name) {
	const ExeImageSection* sec = find_exe_section(exe, name);
	return sec && va >= sec->start && va < sec->end;
}

bool is_data_slot_va(const ExeImageInfo& exe, std::uintptr_t va) {
	if (va == 0 || va < exe.base || va + 4 > exe.end) {
		return false;
	}
	if (va_in_section(exe, va, ".text") || va_in_section(exe, va, ".rdata")) {
		return false;
	}
	return true;
}

// Absolute [imm32] mem op in .text:
// A1/A3 imm32 ; 8B/89 /r with modrm&C7==05
bool decode_abs_mem_op_at(const ExeImageInfo& exe, std::uint32_t insnRva, std::uint32_t& outImmVa,
	std::uint32_t& outImmRva, std::size_t& outInsnLen, bool& outIsLoad) {
	outImmVa = 0;
	outImmRva = 0;
	outInsnLen = 0;
	outIsLoad = false;
	if (!exe_rva_readable(exe, insnRva, 6)) {
		return false;
	}
	const auto* p = reinterpret_cast<const std::uint8_t*>(exe.base) + insnRva;
	if (p[0] == 0xA1 || p[0] == 0xA3) {
		std::memcpy(&outImmVa, p + 1, sizeof(outImmVa));
		outImmRva = insnRva + 1;
		outInsnLen = 5;
		outIsLoad = (p[0] == 0xA1);
		return true;
	}
	if ((p[0] == 0x8B || p[0] == 0x89) && (p[1] & 0xC7) == 0x05) {
		std::memcpy(&outImmVa, p + 2, sizeof(outImmVa));
		outImmRva = insnRva + 2;
		outInsnLen = 6;
		outIsLoad = (p[0] == 0x8B);
		return true;
	}
	return false;
}

bool reloc_is_abs_mem_op(const ExeImageInfo& exe, std::uint32_t immRva, std::uint32_t expectedImmVa, bool* outIsLoad) {
	// Imm sits at +1 (A1/A3) or +2 (8B/89).
	if (immRva >= 1) {
		std::uint32_t immVa = 0;
		std::uint32_t gotImmRva = 0;
		std::size_t len = 0;
		bool isLoad = false;
		if (decode_abs_mem_op_at(exe, immRva - 1, immVa, gotImmRva, len, isLoad) && gotImmRva == immRva &&
		    immVa == expectedImmVa) {
			if (outIsLoad) {
				*outIsLoad = isLoad;
			}
			return true;
		}
	}
	if (immRva >= 2) {
		std::uint32_t immVa = 0;
		std::uint32_t gotImmRva = 0;
		std::size_t len = 0;
		bool isLoad = false;
		if (decode_abs_mem_op_at(exe, immRva - 2, immVa, gotImmRva, len, isLoad) && gotImmRva == immRva &&
		    immVa == expectedImmVa) {
			if (outIsLoad) {
				*outIsLoad = isLoad;
			}
			return true;
		}
	}
	return false;
}

void collect_abs_mem_load_slots(const ExeImageInfo& exe, const std::unordered_set<std::uint32_t>& relocRvas,
	std::uint32_t fnRva, std::size_t maxScan, std::vector<std::uint32_t>& outSlotVas, lua_State* L) {
	outSlotVas.clear();
	const ExeImageSection* text = exe_text_section(exe);
	if (!text || fnRva < text->rva) {
		return;
	}
	const std::uint32_t textEnd = text->rva + text->virtualSize;
	std::uint32_t endRva = fnRva + static_cast<std::uint32_t>(maxScan);
	if (endRva > textEnd) {
		endRva = textEnd;
	}

	std::unordered_set<std::uint32_t> seen;
	for (std::uint32_t rva = fnRva; rva + 5 <= endRva;) {
		std::uint32_t immVa = 0;
		std::uint32_t immRva = 0;
		std::size_t insnLen = 0;
		bool isLoad = false;
		if (!decode_abs_mem_op_at(exe, rva, immVa, immRva, insnLen, isLoad)) {
			++rva;
			continue;
		}
		if (!isLoad || !relocRvas.count(immRva) || !is_data_slot_va(exe, immVa)) {
			rva += static_cast<std::uint32_t>(insnLen);
			continue;
		}
		if (seen.insert(immVa).second) {
			outSlotVas.push_back(immVa);
			char buf[128];
			std::snprintf(buf, sizeof(buf),
				"[GetApp] memload insnRva=0x%X slotRva=0x%X", rva, exe_va_to_rva(exe, immVa));
			log_msg(L, buf);
		}
		rva += static_cast<std::uint32_t>(insnLen);
	}
}

// O(relocs) - only inspect HIGHLOW sites in .text whose imm equals the candidate
std::size_t count_abs_mem_op_refs(const ExeImageInfo& exe, const std::unordered_set<std::uint32_t>& relocRvas,
	std::uint32_t slotVa) {
	const ExeImageSection* text = exe_text_section(exe);
	if (!text || slotVa == 0) {
		return 0;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	const std::uint32_t textBegin = text->rva;
	const std::uint32_t textEnd = text->rva + text->virtualSize;
	std::size_t count = 0;
	for (std::uint32_t immRva : relocRvas) {
		if (immRva < textBegin || immRva + 4 > textEnd) {
			continue;
		}
		std::uint32_t imm = 0;
		std::memcpy(&imm, base + immRva, sizeof(imm));
		if (imm != slotVa) {
			continue;
		}
		if (reloc_is_abs_mem_op(exe, immRva, slotVa, nullptr)) {
			++count;
		}
	}
	return count;
}

// Bind time check only: slot holds a plausible App* with readable Game* field.
// Do not require hangar here that is not ready/needed during mod init
bool runtime_slot_looks_like_app(std::uintptr_t slotVa, std::string& why) {
	why.clear();
	if (!SafeMemory::is_access_allowed(reinterpret_cast<void*>(slotVa), sizeof(std::uint32_t), false)) {
		why = "slot_unreadable";
		return false;
	}
	std::uint32_t app = 0;
	std::memcpy(&app, reinterpret_cast<const void*>(slotVa), sizeof(app));
	if (app < 0x10000) {
		why = "app_null";
		return false;
	}
	if (!SafeMemory::is_access_allowed(reinterpret_cast<void*>(static_cast<std::uintptr_t>(app)), 0x20, false)) {
		why = "app_unreadable";
		return false;
	}
	const std::uintptr_t gameSlot = static_cast<std::uintptr_t>(app) + kOffAppGamePtr;
	if (!SafeMemory::is_access_allowed(reinterpret_cast<void*>(gameSlot), sizeof(std::uint32_t), false)) {
		why = "game_slot_unreadable";
		return false;
	}
	// Game* may still be null during very early init - accept readable slot either way.
	why = "ok";
	return true;
}

bool intersect_unique_fn(const ExeImageInfo& exe, std::uintptr_t& outFnVa, DiscoveryError& err, lua_State* L) {
	std::vector<std::uintptr_t> running{};
	std::vector<std::uintptr_t> noLimit{};
	if (!dynamic::xref_walk::unique_function_vas_for_needle(exe, kRunningGameNeedle, running, err)) {
		err.detail = std::string(kRunningGameNeedle) + " " + err.detail;
		return false;
	}
	DiscoveryError noLimitErr{};
	if (!dynamic::xref_walk::unique_function_vas_for_needle(exe, kNoLimitNeedle, noLimit, noLimitErr)) {
		discovery_error_set(err, noLimitErr.stage, noLimitErr.code,
		                    std::string(kNoLimitNeedle) + " " + noLimitErr.detail);
		return false;
	}

	std::unordered_set<std::uintptr_t> noLimitSet(noLimit.begin(), noLimit.end());
	std::vector<std::uintptr_t> both;
	for (std::uintptr_t fn : running) {
		if (noLimitSet.count(fn)) {
			both.push_back(fn);
		}
	}

	{
		std::ostringstream msg;
		msg << "[GetApp] needles runningFns=" << running.size() << " noLimitFns=" << noLimit.size()
		    << " intersect=" << both.size();
		log_msg(L, msg.str());
	}

	if (both.size() != 1) {
		discovery_error_set(err, DiscoveryStage::Disambiguate, "app_main_loop_fn_count",
		                    "running=" + std::to_string(running.size()) + " no_limit=" +
		                        std::to_string(noLimit.size()) + " intersect=" + std::to_string(both.size()));
		return false;
	}
	outFnVa = both[0];
	{
		char buf[96];
		std::snprintf(buf, sizeof(buf), "[GetApp] mainLoopRva=0x%X", exe_va_to_rva(exe, outFnVa));
		log_msg(L, buf);
	}
	return true;
}
void reset_app_discovery() {
	g_sites = {};
	g_discovered = false;
}

bool discover_app_sites(const ExeImageInfo& exe, DiscoveryError& err, lua_State* L) {
	if (g_discovered) {
		return true;
	}

	std::uintptr_t fnVa = 0;
	if (!intersect_unique_fn(exe, fnVa, err, L)) {
		return false;
	}
	const std::uint32_t fnRva = exe_va_to_rva(exe, fnVa);
	if (fnRva == 0) {
		discovery_error_set(err, DiscoveryStage::Validate, "main_loop_rva_invalid");
		return false;
	}

	std::unordered_set<std::uint32_t> relocRvas;
	if (!collect_highlow_reloc_rvas(exe, relocRvas)) {
		discovery_error_set(err, DiscoveryStage::Exe, "no_highlow_relocs");
		return false;
	}

	std::vector<std::uint32_t> slots;
	collect_abs_mem_load_slots(exe, relocRvas, fnRva, kMainLoopScan, slots, L);
	if (slots.empty()) {
		discovery_error_set(err, DiscoveryStage::Disambiguate, "no_abs_mem_loads_in_main_loop",
		                    "scan=0x" + std::to_string(kMainLoopScan));
		return false;
	}

	std::vector<std::uint32_t> matched;
	std::ostringstream candLog;
	candLog << "[GetApp] candidates:";
	for (std::uint32_t slotVa : slots) {
		const std::size_t refs = count_abs_mem_op_refs(exe, relocRvas, slotVa);
		std::string why;
		const bool ok = runtime_slot_looks_like_app(slotVa, why);
		char buf[160];
		std::snprintf(buf, sizeof(buf), " {slotRva=0x%X refs=%u validate=%s}", exe_va_to_rva(exe, slotVa),
			static_cast<unsigned>(refs), why.c_str());
		candLog << buf;
		if (refs < kExpectedAppMemOpsMin || refs > kExpectedAppMemOpsMax) {
			continue;
		}
		if (!ok) {
			continue;
		}
		matched.push_back(slotVa);
	}
	log_msg(L, candLog.str());

	if (matched.size() != 1) {
		discovery_error_set(err, DiscoveryStage::Disambiguate, "app_slot_ambiguous",
		                    "matched=" + std::to_string(matched.size()) + " memloads=" +
		                        std::to_string(slots.size()));
		return false;
	}

	g_sites.appSingletonRva = exe_va_to_rva(exe, matched[0]);
	g_sites.mainLoopFnRva = fnRva;
	g_discovered = true;
	{
		char buf[128];
		std::snprintf(buf, sizeof(buf), "[GetApp] selected slotRva=0x%X mainLoopRva=0x%X",
			g_sites.appSingletonRva, g_sites.mainLoopFnRva);
		log_msg(L, buf);
	}
	return true;
}

const Sites* cached_app_sites() {
	return g_discovered ? &g_sites : nullptr;
}

bool discover_slot_va(std::uintptr_t& outVa, DiscoveryError& err, lua_State* L) {
	outVa = 0;
	ExeImageInfo exe{};
	if (!get_exe_image_info(exe)) {
		discovery_error_set(err, DiscoveryStage::Exe, "no_process");
		return false;
	}
	if (!discover_app_sites(exe, err, L)) {
		return false;
	}
	const Sites* sites = cached_app_sites();
	if (!sites || sites->appSingletonRva == 0) {
		discovery_error_set(err, DiscoveryStage::Validate, "app_slot_not_found");
		return false;
	}
	outVa = exe_rva_to_va(exe, sites->appSingletonRva);
	return true;
}

} // namespace

GetApp& GetApp::instance() {
	static GetApp g_unit;
	return g_unit;
}

void GetApp::reset() {
	slotVa_ = 0;
	bound_ = false;
	reset_app_discovery();
}

void GetApp::bind(dynamic::BindingReport& report, lua_State* L) {
	if (bound_) {
		return;
	}

	DiscoveryError step{};
	std::uintptr_t slotVa = 0;
	if (!discover_slot_va(slotVa, step, L)) {
		report.add_failure("get_app", step.stage, step.code, step.detail);
		return;
	}

	slotVa_ = slotVa;
	bound_ = true;
	log_bound_sites(L);
}

bool GetApp::is_bound() const {
	return bound_;
}

std::uintptr_t GetApp::slot_va() const {
	return bound_ ? slotVa_ : 0;
}

void GetApp::log_bound_sites(lua_State* L) const {
	if (!bound_ || !L) {
		return;
	}
	const Sites* sites = cached_app_sites();
	char buf[192];
	if (sites) {
		std::snprintf(buf, sizeof(buf),
			"[GetApp] bound slot=0x%X slotRva=0x%X mainLoopRva=0x%X",
			static_cast<unsigned>(slotVa_), sites->appSingletonRva, sites->mainLoopFnRva);
	} else {
		std::snprintf(buf, sizeof(buf), "[GetApp] bound slot=0x%X", static_cast<unsigned>(slotVa_));
	}
	log(L, buf);
}

bool GetApp::get_app(std::uintptr_t* outApp, std::string& err) {
	return instance().get_app_impl(outApp, err);
}

bool GetApp::get_app_impl(std::uintptr_t* outApp, std::string& err) {
	if (!outApp) {
		err = "outApp is null";
		return false;
	}
	*outApp = 0;
	if (!bound_) {
		err = "get_app not_bound; refusing read";
		return false;
	}
	if (slotVa_ == 0) {
		err = "app slot unavailable";
		return false;
	}
	if (!SafeMemory::is_access_allowed(reinterpret_cast<void*>(slotVa_), sizeof(std::uint32_t), false)) {
		err = "app slot unreadable";
		return false;
	}
	std::uint32_t app = 0;
	std::memcpy(&app, reinterpret_cast<const void*>(slotVa_), sizeof(app));
	if (app < 0x10000) {
		err = "App* null or unavailable";
		return false;
	}
	if (!SafeMemory::is_access_allowed(reinterpret_cast<void*>(static_cast<std::uintptr_t>(app)), 0x20, false)) {
		err = "App object is not readable; refusing native read";
		return false;
	}
	*outApp = static_cast<std::uintptr_t>(app);
	return true;
}

} // namespace dynamic::get_app
