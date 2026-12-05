#pragma once

#include "../../../process.h"

#include <cstdint>
#include <vector>

namespace dynamic::console::utils {

bool branch_contains_disp32(const ExeImageInfo& exe, std::uint32_t begin, std::uint32_t span, std::uint32_t disp);

bool find_console_branch_body(const ExeImageInfo& exe, std::uint32_t pushRefRva, std::uint32_t* bodyRva);

bool branch_has_field_marker(const ExeImageInfo& exe, std::uint32_t branch, std::uint32_t span,
	std::uint32_t fieldMarkerDisp);

bool collect_seh_callees_in_window(const ExeImageInfo& exe, std::uint32_t begin, std::uint32_t span,
	std::vector<std::uint32_t>* targets);

bool collect_near_callees_in_window(const ExeImageInfo& exe, std::uint32_t begin, std::uint32_t span,
	std::vector<std::uint32_t>* targets);

bool search_map_handler_loose(const ExeImageInfo& exe, std::uint32_t pushRefRva, std::uint32_t* handlerRva);

std::uint32_t next_near_call_site(const ExeImageInfo& exe, std::uint32_t begin, std::uint32_t limit);

} // namespace dynamic::console::utils
