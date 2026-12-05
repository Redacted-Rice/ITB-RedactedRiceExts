#ifndef DYNAMIC_INTERFACES_H
#define DYNAMIC_INTERFACES_H

#include "binding_status.h"

struct lua_State;

namespace dynamic {

class Binding {
public:
	virtual ~Binding() = default;

	virtual void reset() = 0;
	virtual void bind(BindingReport& report, lua_State* L = nullptr) = 0;
	virtual bool is_bound() const = 0;
	virtual void log_bound_sites(lua_State* L) const = 0;
};

template <typename TAnchor>
class AnchorBinding : public Binding {
public:
	virtual TAnchor get_anchor() = 0;
};

// The common and functions are varied enough I don't think its helpful to have more
// specific interfaces for them

} // namespace dynamic

#endif
