#include "stdafx.h"
#include "patch.h"
#include "../../bind/binding_status.h"
#include "../../internal/scan/exe_scan.h"
#include "../../../log.h"
#include "../../internal/scan/image_patch.h"
#include "../../../process.h"

#include <cstring>
#include <string>

namespace dynamic::squad_disabled_ends_game {

namespace {

constexpr std::uint8_t kEndsGame[2] = { 0x75, 0x0A };   // jne +0x0A — vanilla
constexpr std::uint8_t kContinues[2]  = { 0xEB, 0x0A };   // jmp +0x0A — patched

constexpr std::uint8_t kAfter[6] = { 0xC7, 0x86, 0x00, 0x19, 0x00, 0x00 };

constexpr std::size_t kSigBefore = 2;
constexpr std::size_t kSigAfter = sizeof(kAfter);
constexpr std::size_t kSiteSpan = kSigBefore + 2 + kSigAfter;

std::uint32_t find_branch_site_rva(const ExeImageInfo& exe) {
	const ExeImageSection* text = exe_text_section(exe);
	if (!text || text->virtualSize < kSiteSpan || exe.base == 0) {
		return 0;
	}

	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	const std::uint32_t textRva = text->rva;
	const std::uint32_t textSize = text->virtualSize;
	const std::uint8_t* scan = base + textRva + kSigBefore;
	const std::uint8_t* scanEnd = base + textRva + textSize - (2 + kSigAfter);

	for (; scan <= scanEnd; ++scan) {
		if (scan[-2] != 0x84 || scan[-1] != 0xC0) {
			continue;
		}
		const std::uint8_t op = scan[0];
		if (scan[1] != 0x0A || (op != 0x75 && op != 0xEB)) {
			continue;
		}
		if (std::memcmp(scan + 2, kAfter, kSigAfter) != 0) {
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

	const std::uint32_t branchRva = find_branch_site_rva(exe);
	if (branchRva == 0) {
		discovery_error_set(err, DiscoveryStage::Disambiguate, "branch_site_not_found",
			"unsupported game executable");
		return false;
	}

	out.branchRva = branchRva;
	out.branchVa = exe_rva_to_va(exe, branchRva);
	return true;
}

bool read_branch_ends_game(const std::uintptr_t branchVa, bool& endsGame) {
	if (!is_readable(branchVa, 2)) {
		return false;
	}
	if (bytes_equal_at(branchVa, kEndsGame, 2)) {
		endsGame = true;
		return true;
	}
	if (bytes_equal_at(branchVa, kContinues, 2)) {
		endsGame = false;
		return true;
	}
	return false;
}

} // namespace

SquadDisabledEndsGame& SquadDisabledEndsGame::instance() {
	static SquadDisabledEndsGame g_unit;
	return g_unit;
}

void SquadDisabledEndsGame::reset() {
	sites_ = {};
	bound_ = false;
}

void SquadDisabledEndsGame::bind(dynamic::BindingReport& report, lua_State* /*L*/) {
	if (bound_) {
		return;
	}

	Sites sites{};
	DiscoveryError discoverErr{};
	if (!discover_sites(sites, discoverErr)) {
		report.add_failure("squad_disabled_ends_game", discoverErr.stage, discoverErr.code, discoverErr.detail);
		return;
	}

	sites_ = sites;
	bound_ = true;
}

bool SquadDisabledEndsGame::is_bound() const {
	return bound_;
}

const Sites* SquadDisabledEndsGame::sites() const {
	return bound_ ? &sites_ : nullptr;
}

void SquadDisabledEndsGame::log_bound_sites(lua_State* L) const {
	const Sites* sites = this->sites();
	if (!sites) {
		return;
	}

	bool endsGame = false;
	const bool known = read_branch_ends_game(sites->branchVa, endsGame);
	const std::string msg = std::string("[MechsDisabledEndsGame] bound branch_rva=") + std::to_string(sites->branchRva)
		+ " branch_va=" + std::to_string(sites->branchVa)
		+ " ends_game=" + (known ? (endsGame ? "true" : "false") : "unknown");
	log(L, msg);
}

int SquadDisabledEndsGame::get_ends_game(bool& endsGame, std::string& err) const {
	err.clear();
	const Sites* sites = this->sites();
	if (!sites || sites->branchVa == 0) {
		err = "not_bound; refusing read (call dynamic:bind() first)";
		return 0;
	}
	if (!read_branch_ends_game(sites->branchVa, endsGame)) {
		err = "unsupported game executable (branch bytes differ)";
		return 0;
	}
	return 1;
}

int SquadDisabledEndsGame::set_ends_game(const bool endsGame, std::string& err) {
	err.clear();
	const Sites* sites = this->sites();
	if (!sites || sites->branchVa == 0) {
		err = "not_bound; refusing patch (call dynamic:bind() first)";
		return 0;
	}

	const std::uintptr_t site = sites->branchVa;
	bool atEndsGame = false;
	if (!read_branch_ends_game(site, atEndsGame)) {
		err = "unsupported game executable (branch bytes differ)";
		return 0;
	}

	if (endsGame == atEndsGame) {
		return 1;
	}

	const std::uint8_t* bytes = endsGame ? kEndsGame : kContinues;
	if (!dynamic::write_image_bytes(reinterpret_cast<void*>(site), bytes, 2)) {
		err = "could not patch the branch site in the game module";
		return 0;
	}

	return 1;
}

} // namespace dynamic::squad_disabled_ends_game