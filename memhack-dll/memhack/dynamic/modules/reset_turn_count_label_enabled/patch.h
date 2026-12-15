#ifndef DYNAMIC_RESET_TURN_COUNT_LABEL_ENABLED_PATCH_H
#define DYNAMIC_RESET_TURN_COUNT_LABEL_ENABLED_PATCH_H

#include "../../bind/interfaces.h"

#include <cstdint>
#include <string>

struct lua_State;

namespace dynamic::reset_turn_count_label_enabled {

struct Sites {
	std::uint32_t gateRva = 0;
	std::uintptr_t gateVa = 0;
	std::uint8_t vanillaBytes[17] = {};
	bool hasVanillaBytes = false;
};

class ResetTurnCountLabelEnabled : public dynamic::Binding {
public:
	static ResetTurnCountLabelEnabled& instance();

	void reset() override;
	void bind(dynamic::BindingReport& report, lua_State* L = nullptr) override;
	bool is_bound() const override;
	void log_bound_sites(lua_State* L) const override;
	const Sites* sites() const;

	// When enabled, reset turn shows "(N)" based on if N > 1 instead of if Isaac is present
	// Returns 1 on success, 0 on failure (err set).
	int set_label_enabled(bool enabled, std::string& err);
	int get_label_enabled(bool& enabled, std::string& err) const;

private:
	ResetTurnCountLabelEnabled() = default;

	Sites sites_{};
	bool bound_ = false;
};

} // namespace dynamic::reset_turn_count_label_enabled

#endif