#ifndef DYNAMIC_LOOKUP_ERROR_H
#define DYNAMIC_LOOKUP_ERROR_H

#include <cstdint>
#include <string>

namespace dynamic {

void set_lookup_error(const char* err);
void set_lookup_error(const std::string& err);

// For SEH excpetions during lookup
void set_lookup_invoke_exception(std::uint32_t code);

const char* lookup_last_error();

} // namespace dynamic

#endif