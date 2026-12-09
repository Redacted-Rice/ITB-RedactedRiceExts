#include "stdafx.h"
#include "command_rich.h"
#include "layout.h"
#include "console.h"
#include "utils/branch_scan.h"
#include "utils/invoke_helpers.h"
#include "../common/game_objects.h"
#include "../exe_scan.h"
#include "../invoke_error.h"
#include "../xref_walk.h"
#include "../../log.h"
#include "../../process.h"
#include "../../safememory.h"

#include <sstream>
#include <vector>

namespace dynamic::console::command_rich {

namespace {

struct TokenHandlers {
	std::uint32_t handlerRvas[2]{};
};

bool resolve_rich_handlers(const ExeImageInfo& exe, std::uint32_t branchRva, std::uint32_t branchSpan,
	TokenHandlers* out) {
	std::vector<std::uint32_t> seh;
	if (!utils::collect_seh_callees_in_window(exe, branchRva, branchSpan, &seh) || seh.size() < 2) {
		return false;
	}
	out->handlerRvas[0] = seh[0];
	out->handlerRvas[1] = seh[1];
	return true;
}

bool match_rich(const dynamic::xref_walk::WalkContext& ctx, std::uint32_t /*strRva*/, std::uint32_t refRva,
	void* result) {
	const ExeImageInfo& exe = *ctx.exe;
	auto* out = static_cast<TokenHandlers*>(result);
	std::uint32_t branch = 0;
	if (!utils::find_console_branch_body(exe, refRva, &branch)) {
		return false;
	}
	constexpr std::uint32_t kBranchSpan = 0x120u;
	if (!utils::branch_has_field_marker(exe, branch, kBranchSpan, kConsoleResourcesFieldDisp)) {
		return false;
	}
	return resolve_rich_handlers(exe, branch, kBranchSpan, out);
}

constexpr std::uint32_t kDefaultRichResourcesAmount = 1000u;
constexpr std::uint32_t kDefaultRichReputationAmount = 30u;

int invoke_rich_step(lua_State* L, void* fn, const char* label, const char* entry, std::uint32_t amount) {
	std::string err;

	std::uintptr_t game = 0;
	if (!dynamic::common::game_objects::game_map_addr(L, &game, err)) {
		return utils::push_fail(L, entry, err);
	}

	if (fn == nullptr) {
		return utils::push_fail(L, entry, "handler not bound");
	}

	auto* console = reinterpret_cast<std::uint8_t*>(game + kGameConsoleDisp);
	auto* target = console + kConsoleResourcesFieldDisp;
	if (!SafeMemory::is_access_allowed(target, 0x40, true)) {
		std::ostringstream msg;
		msg << "GameplayConsole+0x" << std::hex << kConsoleResourcesFieldDisp
		    << " is not writable; refusing native call";
		return utils::push_fail(L, entry, msg.str());
	}
	if (!utils::guarded_thiscall_1(fn, target, amount)) {
		std::ostringstream msg;
		msg << label << " faulted inside the game (" << dynamic::format_invoke_fault() << "); caught by SEH";
		return utils::push_fail(L, entry, msg.str());
	}

	lua_pushboolean(L, 1);
	return 1;
}

bool discover(const ExeImageInfo& exe, std::uintptr_t& outResourcesFn, std::uintptr_t& outReputationFn,
	DiscoveryError& err, lua_State* L) {
	outResourcesFn = 0;
	outReputationFn = 0;
	TokenHandlers rich{};
	if (!dynamic::xref_walk::walk_string_command(exe, "rich", match_rich, &rich, err)) {
		err.detail = std::string("rich ") + err.detail;
		return false;
	}
	outResourcesFn = exe_rva_to_va(exe, rich.handlerRvas[0]);
	outReputationFn = exe_rva_to_va(exe, rich.handlerRvas[1]);
	std::ostringstream detail;
	detail << "rich0Rva=0x" << std::hex << rich.handlerRvas[0] << " rich1Rva=0x" << rich.handlerRvas[1];
	log_discovered_command(L, "rich", detail.str());
	return true;
}

} // namespace

CommandRich& CommandRich::instance() {
	static CommandRich g_unit;
	return g_unit;
}

void CommandRich::reset() {
	resourcesFn_ = 0;
	reputationFn_ = 0;
	bound_ = false;
}

void CommandRich::bind(dynamic::BindingReport& report, lua_State* L) {
	if (bound_) {
		return;
	}
	ExeImageInfo image{};
	if (!get_exe_image_info(image)) {
		report.add_failure("console_rich", DiscoveryStage::Exe, "no_process");
		return;
	}
	DiscoveryError err{};
	if (!discover(image, resourcesFn_, reputationFn_, err, L)) {
		report.add_failure("console_rich", err.stage, err.code, err.detail);
		return;
	}
	bound_ = true;
}

bool CommandRich::is_bound() const {
	return bound_;
}

void CommandRich::log_bound_sites(lua_State* L) const {
	if (!L || !bound_) {
		return;
	}
	log(L, std::string("[ConsoleRich] bound resources=") + std::to_string(resourcesFn_)
		+ " reputation=" + std::to_string(reputationFn_));
}

int CommandRich::invoke(lua_State* L) {
	if (!bound_) {
		return utils::push_fail(L, "rich", "not_bound; refusing native call (call dynamic:bind() first)");
	}

	struct Step {
		void* fn;
		const char* label;
		const char* entry;
		std::uint32_t amount;
	};

	const Step steps[] = {
		{ reinterpret_cast<void*>(resourcesFn_), "richResources", "rich", kDefaultRichResourcesAmount },
		{ reinterpret_cast<void*>(reputationFn_), "richReputation", "rich", kDefaultRichReputationAmount },
	};

	for (const Step& step : steps) {
		const int n = invoke_rich_step(L, step.fn, step.label, step.entry, step.amount);
		if (n != 1) {
			return n;
		}
		lua_pop(L, 1);
	}

	lua_pushboolean(L, 1);
	return 1;
}

int CommandRich::invoke_resources(lua_State* L) {
	if (!bound_) {
		return utils::push_fail(L, "richResources", "not_bound; refusing native call (call dynamic:bind() first)");
	}
	return invoke_rich_step(L, reinterpret_cast<void*>(resourcesFn_), "richResources", "richResources",
		kDefaultRichResourcesAmount);
}

int CommandRich::invoke_reputation(lua_State* L) {
	if (!bound_) {
		return utils::push_fail(L, "richReputation", "not_bound; refusing native call (call dynamic:bind() first)");
	}
	return invoke_rich_step(L, reinterpret_cast<void*>(reputationFn_), "richReputation", "richReputation",
		kDefaultRichReputationAmount);
}

} // namespace dynamic::console::command_rich
