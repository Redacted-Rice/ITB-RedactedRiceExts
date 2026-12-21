#ifndef DYNAMIC_EXE_SCAN_H
#define DYNAMIC_EXE_SCAN_H

// Bind time scans and helpers of loaded Breach.exe

#include "../../../process.h"
#include "x86_instructions.h"

#include <cstddef>
#include <cstdint>
#include <vector>

enum class ExePeSection : std::uint8_t { Text, RData, Data };

struct RvaRange {
	std::uint32_t begin = 0;
	std::uint32_t end = 0;

	bool valid() const { return end > begin; }
	std::uint32_t span() const { return end - begin; }

	static RvaRange from_span(std::uint32_t beginRva, std::uint32_t span) {
		return { beginRva, beginRva + span };
	}
};

const char* exe_pe_section_name(ExePeSection section);

const ExeImageSection* exe_pe_section(const ExeImageInfo& exe, ExePeSection section);

// Clip [beginRva, beginRva + requestSpan) into a PE section. beginRva must lie inside the section
bool exe_clip_section_span(const ExeImageInfo& exe, ExePeSection section, std::uint32_t beginRva,
	std::uint32_t requestSpan, RvaRange* out);

// Clip [beginRva, endRva) to section overlap
bool exe_clip_section_range(const ExeImageInfo& exe, ExePeSection section, std::uint32_t beginRva,
	std::uint32_t endRva, RvaRange* out);

bool read_u8(uintptr_t addr, uint8_t& out);

bool read_s32(uintptr_t addr, int32_t& out);

bool is_readable(uintptr_t addr, size_t len);

bool bytes_equal_at(uintptr_t addr, const std::uint8_t* expected, std::size_t len);

// Near call E8 rel32 at codeAddr. 0 if not a valid readable near call.
uintptr_t call_target_at(uintptr_t codeAddr);

// Same VA or same RVA relative to imageBase.
bool same_code_addr(uintptr_t a, uintptr_t b, uintptr_t imageBase);

bool is_near_call_to(uintptr_t at, uintptr_t target, uintptr_t imageBase);

bool exe_has_highlow_reloc(const ExeImageInfo& exe, std::uint32_t rva);

bool exe_match_seh_routine(const ExeImageInfo& exe, std::uint32_t rva);

bool exe_rva_readable(const ExeImageInfo& exe, std::uint32_t rva, std::size_t len);

std::uint32_t exe_va_to_rva(const ExeImageInfo& exe, std::uintptr_t va);

std::uintptr_t exe_rva_to_va(const ExeImageInfo& exe, std::uint32_t rva);

const ExeImageSection* exe_text_section(const ExeImageInfo& exe);

const ExeImageSection* exe_rdata_section(const ExeImageInfo& exe);

// Clip [beginRva, beginRva + requestSpan) to a PE section. beginRva must lie inside the section.
bool exe_clip_rva_span(const ExeImageInfo& exe, const char* sectionName, std::uint32_t beginRva,
	std::uint32_t requestSpan, std::uint32_t* outBeginRva, std::uint32_t* outSpan);

// Clip [beginRva, endRva) to a PE section (end exclusive). Returns false if range does not overlap.
bool exe_clip_rva_range(const ExeImageInfo& exe, const char* sectionName, std::uint32_t beginRva,
	std::uint32_t endRva, std::uint32_t* outBeginRva, std::uint32_t* outEndRva);

std::vector<std::uint32_t> exe_find_cstr_rvas(const ExeImageInfo& exe, const char* literal);

std::vector<std::uintptr_t> exe_find_cstr_addrs(const ExeImageInfo& exe, const char* literal);

std::vector<std::uint32_t> exe_text_imm32_va_refs(const ExeImageInfo& exe, std::uint32_t targetVa);

std::uint32_t exe_decode_near_call_rva(const ExeImageInfo& exe, std::uint32_t callRva);

std::uint32_t exe_guess_function_start_rva(const ExeImageInfo& exe, std::uint32_t siteRva);

bool exe_text_body_calls_va(const ExeImageInfo& exe, std::uint32_t funcStartRva, std::size_t maxScanBytes,
	std::uintptr_t targetVa);

#endif