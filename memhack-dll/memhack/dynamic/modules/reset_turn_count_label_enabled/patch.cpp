#include "stdafx.h"
#include "patch.h"
#include "../../bind/binding_status.h"
#include "../../internal/scan/exe_scan.h"
#include "../../../log.h"
#include "../../internal/scan/image_patch.h"
#include "../../../process.h"

#include <cstring>
#include <string>

namespace dynamic::reset_turn_count_label_enabled {

namespace {

constexpr std::size_t kGateLen = 10u;
constexpr std::size_t kTailLen = 7u;
constexpr std::size_t kSiteSpan = kGateLen + kTailLen;

// Replaces the vanilla check for Isaac with a generic check for > 1 turn count
// to display the "(N)" label
constexpr std::uint8_t kVanillaTail[kTailLen] = { 0x78, 0x8B, 0x93, 0x5C, 0x45, 0x00, 0x00 };
constexpr std::uint8_t kCounterGate[kGateLen] = { 0x83, 0xBB, 0x5C, 0x45, 0x00, 0x00, 0x01, 0x7E, 0x7A, 0x90 };
constexpr std::uint8_t kCounterTail[kTailLen] = { 0x90, 0x8B, 0x93, 0x5C, 0x45, 0x00, 0x00 };

bool gate_prefix_matches(const std::uint8_t* scan) {
	return scan[0] == 0x8B && scan[1] == 0xCB && scan[2] == 0xE8 && scan[7] == 0x84 && scan[8] == 0xC0
	    && (scan[9] == 0x74 || scan[9] == 0xEB);
}

bool read_site_mode(const std::uintptr_t gateVa, const Sites& sites, bool& counterBased) {
	if (!is_readable(gateVa, kSiteSpan)) {
		return false;
	}
	const auto* at = reinterpret_cast<const std::uint8_t*>(gateVa);
	if (std::memcmp(at, kCounterGate, kGateLen) == 0 && std::memcmp(at + kGateLen, kCounterTail, kTailLen) == 0) {
		counterBased = true;
		return true;
	}
	if (sites.hasVanillaBytes && std::memcmp(at, sites.vanillaBytes, kSiteSpan) == 0) {
		counterBased = false;
		return true;
	}
	return false;
}

std::uint32_t find_gate_site_rva(const ExeImageInfo& exe) {
	const ExeImageSection* text = exe_text_section(exe);
	if (!text || text->virtualSize < kSiteSpan || exe.base == 0) {
		return 0;
	}

	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	const std::uint32_t textRva = text->rva;
	const std::uint32_t textSize = text->virtualSize;
	const std::uint8_t* scan = base + textRva;
	const std::uint8_t* scanEnd = base + textRva + textSize - kSiteSpan;

	for (; scan <= scanEnd; ++scan) {
		if (!gate_prefix_matches(scan)) {
			continue;
		}
		if (std::memcmp(scan + kGateLen, kVanillaTail, kTailLen) != 0) {
			continue;
		}
		const std::int32_t rel = *reinterpret_cast<const std::int32_t*>(scan + 3);
		const std::uintptr_t callEnd = reinterpret_cast<std::uintptr_t>(scan + 7);
		const std::uintptr_t target = callEnd + rel;
		if (!is_readable(target, 1) || *reinterpret_cast<const std::uint8_t*>(target) != 0x55) {
			continue;
		}
		return static_cast<std::uint32_t>(scan - base);
	}
	return 0;
}

bool discover_sites(Sites& out, DiscoveryError& err) {
	ExeImageInfo exe{};
	if (!get_exe_image_info(exe)) {
		discovery_error_set(err, DiscoveryStage::Exe, "no_process");
		return false;
	}

	const std::uint32_t gateRva = find_gate_site_rva(exe);
	if (gateRva == 0) {
		discovery_error_set(err, DiscoveryStage::Disambiguate, "reset_label_gate_not_found",
			"unsupported game executable");
		return false;
	}

	out.gateRva = gateRva;
	out.gateVa = exe_rva_to_va(exe, gateRva);
	if (!is_readable(out.gateVa, kSiteSpan)) {
		discovery_error_set(err, DiscoveryStage::Validate, "reset_label_gate_unreadable");
		return false;
	}
	std::memcpy(out.vanillaBytes, reinterpret_cast<const void*>(out.gateVa), kSiteSpan);
	if (out.vanillaBytes[9] == 0xEB) {
		out.vanillaBytes[9] = 0x74;
	}
	out.hasVanillaBytes = true;
	return true;
}

} // namespace

ResetTurnCountLabelEnabled& ResetTurnCountLabelEnabled::instance() {
	static ResetTurnCountLabelEnabled g_unit;
	return g_unit;
}

void ResetTurnCountLabelEnabled::reset() {
	sites_ = {};
	bound_ = false;
}

void ResetTurnCountLabelEnabled::bind(dynamic::BindingReport& report, lua_State* /*L*/) {
	if (bound_) {
		return;
	}

	Sites sites{};
	DiscoveryError discoverErr{};
	if (!discover_sites(sites, discoverErr)) {
		report.add_failure("reset_turn_count_label_enabled", discoverErr.stage, discoverErr.code, discoverErr.detail);
		return;
	}

	sites_ = sites;
	bound_ = true;
}

bool ResetTurnCountLabelEnabled::is_bound() const {
	return bound_;
}

const Sites* ResetTurnCountLabelEnabled::sites() const {
	return bound_ ? &sites_ : nullptr;
}

void ResetTurnCountLabelEnabled::log_bound_sites(lua_State* L) const {
	const Sites* sites = this->sites();
	if (!sites) {
		return;
	}

	bool counterBased = false;
	const bool known = read_site_mode(sites->gateVa, *sites, counterBased);
	const std::string msg = std::string("[ResetTurnCountLabelEnabled] bound gate_rva=") + std::to_string(sites->gateRva)
		+ " gate_va=" + std::to_string(sites->gateVa)
		+ " label_enabled=" + (known ? (counterBased ? "true" : "false") : "unknown");
	log(L, msg);
}

int ResetTurnCountLabelEnabled::get_label_enabled(bool& enabled, std::string& err) const {
	err.clear();
	const Sites* sites = this->sites();
	if (!sites || sites->gateVa == 0) {
		err = "not_bound; refusing read (call dynamic:bind() first)";
		return 0;
	}
	if (!read_site_mode(sites->gateVa, *sites, enabled)) {
		err = "unsupported game executable (gate bytes differ)";
		return 0;
	}
	return 1;
}

int ResetTurnCountLabelEnabled::set_label_enabled(const bool enabled, std::string& err) {
	err.clear();
	const Sites* sites = this->sites();
	if (!sites || sites->gateVa == 0 || !sites->hasVanillaBytes) {
		err = "not_bound - refusing patch (call dynamic:bind() first)";
		return 0;
	}

	bool atCounter = false;
	if (!read_site_mode(sites->gateVa, *sites, atCounter)) {
		err = "unsupported game executable (check bytes differ)";
		return 0;
	}

	if (enabled == atCounter) {
		return 1;
	}

	if (enabled) {
		if (!dynamic::write_image_bytes(reinterpret_cast<void*>(sites->gateVa), kCounterGate, kGateLen)) {
			err = "could not patch the reset label gate in the game module";
			return 0;
		}
		if (!dynamic::write_image_bytes(reinterpret_cast<void*>(sites->gateVa + kGateLen), kCounterTail, kTailLen)) {
			err = "could not patch the reset label gate tail in the game module";
			return 0;
		}
	} else if (!dynamic::write_image_bytes(reinterpret_cast<void*>(sites->gateVa), sites->vanillaBytes, kSiteSpan)) {
		err = "could not restore the reset label gate in the game module";
		return 0;
	}

	return 1;
}

} // namespace dynamic::reset_turn_count_label_enabled