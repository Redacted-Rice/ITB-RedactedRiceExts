#ifndef DYNAMIC_COMMON_STRING_CTOR_H
#define DYNAMIC_COMMON_STRING_CTOR_H

#include "../interfaces.h"

#include <cstdint>

struct lua_State;

namespace dynamic::common::string_ctor {

class StringCtor : public dynamic::Binding {
public:
	static StringCtor& instance();

	void reset() override;
	void bind(dynamic::BindingReport& report, lua_State* L = nullptr) override;
	bool is_bound() const override;
	void log_bound_sites(lua_State* L) const override;
	std::uintptr_t fn() const;

private:
	StringCtor() = default;
	std::uintptr_t ctorFn_ = 0;
	bool bound_ = false;
};

} // namespace dynamic::common::string_ctor

#endif
