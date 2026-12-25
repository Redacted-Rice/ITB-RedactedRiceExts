#ifndef DYNAMIC_SQUAD_DISABLED_ENDS_GAME_PATCH_H
#define DYNAMIC_SQUAD_DISABLED_ENDS_GAME_PATCH_H

#include "../../bind/interfaces.h"

#include <cstdint>
#include <string>

struct lua_State;

namespace dynamic::squad_disabled_ends_game {

struct Sites {
	std::uint32_t branchRva = 0;
	std::uintptr_t branchVa = 0;
};

class SquadDisabledEndsGame : public dynamic::Binding {
public:
	static SquadDisabledEndsGame& instance();

	void reset() override;
	void bind(dynamic::BindingReport& report, lua_State* L = nullptr) override;
	bool is_bound() const override;
	void log_bound_sites(lua_State* L) const override;
	const Sites* sites() const;

	// When endsGame is true, a disabled squad ends the mission (vanilla). When false,
	// the failure branch is patched so the mission can continue.
	// Returns 1 on success (including already in target state), 0 on failure (err set).
	int set_ends_game(bool endsGame, std::string& err);

	// Reads the current branch mode from the bound site. endsGame true = vanilla jne.
	// Returns 1 on success, 0 on failure (err set).
	int get_ends_game(bool& endsGame, std::string& err) const;

private:
	SquadDisabledEndsGame() = default;

	Sites sites_{};
	bool bound_ = false;
};

} // namespace dynamic::squad_disabled_ends_game

#endif