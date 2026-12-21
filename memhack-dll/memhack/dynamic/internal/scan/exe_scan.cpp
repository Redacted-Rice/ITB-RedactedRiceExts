#include "stdafx.h"
#include "exe_scan.h"
#include "../../../safememory.h"

#include <cstring>

namespace x86 = dynamic::scan::x86;

bool read_u8(uintptr_t addr, uint8_t& out) {
	if (!SafeMemory::is_access_allowed(reinterpret_cast<void*>(addr), 1, false)) {
		return false;
	}
	memcpy(&out, reinterpret_cast<const void*>(addr), 1);
	return true;
}

bool read_s32(uintptr_t addr, int32_t& out) {
	uint8_t b[4];
	for (int i = 0; i < 4; ++i) {
		if (!read_u8(addr + static_cast<uintptr_t>(i), b[i])) {
			return false;
		}
	}
	const uint32_t u = b[0] + (b[1] << 8) + (b[2] << 16) + (b[3] << 24);
	out = static_cast<int32_t>(u);
	return true;
}

bool is_readable(uintptr_t addr, size_t len) {
	return SafeMemory::is_access_allowed(reinterpret_cast<void*>(addr), len, false);
}

bool bytes_equal_at(uintptr_t addr, const std::uint8_t* expected, std::size_t len) {
	if (!expected || len == 0 || !is_readable(addr, len)) {
		return false;
	}
	return std::memcmp(reinterpret_cast<const void*>(addr), expected, len) == 0;
}

uintptr_t call_target_at(uintptr_t codeAddr) {
	uint8_t op = 0;
	if (!read_u8(codeAddr, op) || op != x86::kOpNearCall) {
		return 0;
	}
	int32_t rel = 0;
	if (!read_s32(codeAddr + 1, rel)) {
		return 0;
	}
	return codeAddr + x86::kNearCallSize + static_cast<uintptr_t>(static_cast<intptr_t>(rel));
}

bool same_code_addr(uintptr_t a, uintptr_t b, uintptr_t imageBase) {
	if (a == 0 || b == 0) {
		return false;
	}
	if (a == b) {
		return true;
	}
	return imageBase != 0 && (a - imageBase) == (b - imageBase);
}

bool is_near_call_to(uintptr_t at, uintptr_t target, uintptr_t imageBase) {
	uint8_t op = 0;
	if (!read_u8(at, op) || op != x86::kOpNearCall) {
		return false;
	}
	return same_code_addr(call_target_at(at), target, imageBase);
}

namespace {

constexpr std::uint8_t kSehPrefix[] = { 0x55, 0x8B, 0xEC, 0x6A, 0xFF, 0x68 };

const IMAGE_NT_HEADERS32* nt_headers32(const ExeImageInfo& exe) {
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	if (!exe_rva_readable(exe, 0, sizeof(IMAGE_DOS_HEADER))) {
		return nullptr;
	}
	const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
	if (dos->e_magic != IMAGE_DOS_SIGNATURE) {
		return nullptr;
	}
	const std::uint32_t ntRva = static_cast<std::uint32_t>(dos->e_lfanew);
	if (!exe_rva_readable(exe, ntRva, sizeof(IMAGE_NT_HEADERS32))) {
		return nullptr;
	}
	const auto* nh = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + ntRva);
	if (nh->Signature != IMAGE_NT_SIGNATURE ||
	    nh->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC) {
		return nullptr;
	}
	return nh;
}

std::vector<uintptr_t> find_string_in_range(uintptr_t start, size_t size, const char* needle, size_t needleLen) {
	std::vector<uintptr_t> hits;
	if (!needle || needleLen == 0 || size < needleLen) {
		return hits;
	}
	if (!SafeMemory::is_access_allowed(reinterpret_cast<void*>(start), size, false)) {
		return hits;
	}

	const uint8_t* data = reinterpret_cast<const uint8_t*>(start);
	if (size < needleLen + 1) {
		return hits;
	}
	const size_t limit = size - (needleLen + 1);
	for (size_t i = 0; i <= limit; ++i) {
		if (i > 0 && data[i - 1] != '\0') {
			continue;
		}
		if (memcmp(data + i, needle, needleLen) != 0) {
			continue;
		}
		if (data[i + needleLen] != '\0') {
			continue;
		}
		hits.push_back(start + i);
	}
	return hits;
}

std::vector<std::uint32_t> rva_hits_from_addrs(const ExeImageInfo& exe, const std::vector<uintptr_t>& addrs) {
	std::vector<std::uint32_t> out;
	out.reserve(addrs.size());
	for (uintptr_t addr : addrs) {
		if (addr < exe.base || addr >= exe.end) {
			continue;
		}
		out.push_back(static_cast<std::uint32_t>(addr - exe.base));
	}
	return out;
}

} // namespace

bool exe_rva_readable(const ExeImageInfo& exe, std::uint32_t rva, std::size_t len) {
	if (exe.base == 0 || len == 0) {
		return false;
	}
	const uintptr_t va = exe.base + rva;
	if (va < exe.base || va + len > exe.end) {
		return false;
	}
	return is_readable(va, len);
}

std::uint32_t exe_va_to_rva(const ExeImageInfo& exe, std::uintptr_t va) {
	if (va < exe.base) {
		return 0;
	}
	return static_cast<std::uint32_t>(va - exe.base);
}

std::uintptr_t exe_rva_to_va(const ExeImageInfo& exe, std::uint32_t rva) {
	return exe.base + rva;
}

const char* exe_pe_section_name(ExePeSection section) {
	switch (section) {
	case ExePeSection::Text:
		return ".text";
	case ExePeSection::RData:
		return ".rdata";
	case ExePeSection::Data:
		return ".data";
	}
	return "";
}

const ExeImageSection* exe_pe_section(const ExeImageInfo& exe, ExePeSection section) {
	return find_exe_section(exe, exe_pe_section_name(section));
}

const ExeImageSection* exe_text_section(const ExeImageInfo& exe) {
	return exe_pe_section(exe, ExePeSection::Text);
}

const ExeImageSection* exe_rdata_section(const ExeImageInfo& exe) {
	return exe_pe_section(exe, ExePeSection::RData);
}

static bool exe_clip_rva_span(const ExeImageInfo& exe, const char* sectionName, std::uint32_t beginRva,
	std::uint32_t requestSpan, std::uint32_t* outBeginRva, std::uint32_t* outSpan) {
	if (!outBeginRva || !outSpan || requestSpan == 0 || !sectionName) {
		return false;
	}
	const ExeImageSection* section = find_exe_section(exe, sectionName);
	if (!section) {
		return false;
	}
	const std::uint32_t sectionEnd = section->rva + section->virtualSize;
	if (beginRva < section->rva || beginRva >= sectionEnd) {
		return false;
	}
	const std::uint32_t maxSpan = sectionEnd - beginRva;
	*outBeginRva = beginRva;
	*outSpan = (requestSpan < maxSpan) ? requestSpan : maxSpan;
	return *outSpan > 0;
}

static bool exe_clip_rva_range(const ExeImageInfo& exe, const char* sectionName, std::uint32_t beginRva,
	std::uint32_t endRva, std::uint32_t* outBeginRva, std::uint32_t* outEndRva) {
	if (!outBeginRva || !outEndRva || endRva <= beginRva || !sectionName) {
		return false;
	}
	const ExeImageSection* section = find_exe_section(exe, sectionName);
	if (!section) {
		return false;
	}
	const std::uint32_t sectionEnd = section->rva + section->virtualSize;
	std::uint32_t clippedBegin = beginRva;
	std::uint32_t clippedEnd = endRva;
	if (clippedBegin < section->rva) {
		clippedBegin = section->rva;
	}
	if (clippedEnd > sectionEnd) {
		clippedEnd = sectionEnd;
	}
	if (clippedBegin >= clippedEnd) {
		return false;
	}
	*outBeginRva = clippedBegin;
	*outEndRva = clippedEnd;
	return true;
}

bool exe_pe_section_rva_range(const ExeImageInfo& exe, ExePeSection section, RvaRange* out) {
	if (!out) {
		return false;
	}
	const ExeImageSection* sec = exe_pe_section(exe, section);
	if (!sec || sec->virtualSize == 0) {
		return false;
	}
	out->begin = sec->rva;
	out->end = sec->rva + sec->virtualSize;
	return out->valid();
}

bool exe_clip_section_span(const ExeImageInfo& exe, ExePeSection section, std::uint32_t beginRva,
	std::uint32_t requestSpan, RvaRange* out) {
	if (!out) {
		return false;
	}
	std::uint32_t clippedSpan = 0;
	if (!exe_clip_rva_span(exe, exe_pe_section_name(section), beginRva, requestSpan, &out->begin, &clippedSpan)) {
		return false;
	}
	out->end = out->begin + clippedSpan;
	return out->valid();
}

bool exe_clip_section_range(const ExeImageInfo& exe, ExePeSection section, std::uint32_t beginRva,
	std::uint32_t endRva, RvaRange* out) {
	if (!out) {
		return false;
	}
	return exe_clip_rva_range(exe, exe_pe_section_name(section), beginRva, endRva, &out->begin, &out->end);
}

bool exe_has_highlow_reloc(const ExeImageInfo& exe, std::uint32_t rva) {
	const auto* nh = nt_headers32(exe);
	if (!nh) {
		return false;
	}
	const auto& dir = nh->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
	if (dir.VirtualAddress == 0 || dir.Size == 0) {
		return false;
	}

	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	std::uint32_t consumed = 0;
	while (consumed + sizeof(IMAGE_BASE_RELOCATION) <= dir.Size) {
		const auto* block =
			reinterpret_cast<const IMAGE_BASE_RELOCATION*>(base + dir.VirtualAddress + consumed);
		if (block->SizeOfBlock < sizeof(IMAGE_BASE_RELOCATION)) {
			break;
		}
		const std::uint32_t count =
			(block->SizeOfBlock - sizeof(IMAGE_BASE_RELOCATION)) / sizeof(std::uint16_t);
		const auto* entries = reinterpret_cast<const std::uint16_t*>(block + 1);
		if (count > 0 && !exe_rva_readable(exe, dir.VirtualAddress + consumed + sizeof(IMAGE_BASE_RELOCATION),
		                                    count * sizeof(std::uint16_t))) {
			break;
		}
		for (std::uint32_t i = 0; i < count; ++i) {
			const std::uint16_t type = static_cast<std::uint16_t>(entries[i] >> 12);
			const std::uint16_t offset = static_cast<std::uint16_t>(entries[i] & 0x0FFF);
			if (type == IMAGE_REL_BASED_HIGHLOW &&
			    block->VirtualAddress + offset == rva) {
				return true;
			}
		}
		consumed += block->SizeOfBlock;
	}
	return false;
}

bool exe_match_seh_routine(const ExeImageInfo& exe, std::uint32_t rva) {
	if (rva == 0 || !exe_rva_readable(exe, rva, sizeof(kSehPrefix))) {
		return false;
	}
	const auto* fn = reinterpret_cast<const std::uint8_t*>(exe.base) + rva;
	if (std::memcmp(fn, kSehPrefix, sizeof(kSehPrefix)) != 0) {
		return false;
	}
	return exe_has_highlow_reloc(exe, rva + 6);
}

std::vector<std::uint32_t> exe_find_cstr_rvas(const ExeImageInfo& exe, const char* literal) {
	std::vector<std::uint32_t> hits;
	if (!literal || literal[0] == '\0' || exe.base == 0) {
		return hits;
	}
	const size_t len = std::strlen(literal);

	const ExeImageSection* rdata = exe_pe_section(exe, ExePeSection::RData);
	if (rdata) {
		auto addrs = find_string_in_range(rdata->start, rdata->virtualSize, literal, len);
		hits = rva_hits_from_addrs(exe, addrs);
	}
	if (hits.empty()) {
		const ExeImageSection* data = exe_pe_section(exe, ExePeSection::Data);
		if (data) {
			auto addrs = find_string_in_range(data->start, data->virtualSize, literal, len);
			hits = rva_hits_from_addrs(exe, addrs);
		}
	}
	return hits;
}

std::vector<std::uintptr_t> exe_find_cstr_addrs(const ExeImageInfo& exe, const char* literal) {
	const std::vector<std::uint32_t> rvas = exe_find_cstr_rvas(exe, literal);
	std::vector<std::uintptr_t> addrs;
	addrs.reserve(rvas.size());
	for (std::uint32_t rva : rvas) {
		addrs.push_back(exe_rva_to_va(exe, rva));
	}
	return addrs;
}

std::vector<std::uint32_t> exe_text_imm32_va_refs(const ExeImageInfo& exe, std::uint32_t targetVa) {
	std::vector<std::uint32_t> refs;
	RvaRange text{};
	if (!exe_pe_section_rva_range(exe, ExePeSection::Text, &text)) {
		return refs;
	}

	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	const std::uint32_t textSpan = text.span();

	for (std::uint32_t i = 0; i + x86::kPushImm32Size <= textSpan; ++i) {
		const std::uint32_t rva = text.begin + i;
		const std::uint8_t* p = base + rva;
		if (p[0] == x86::kOpPushImm32) {
			std::uint32_t imm = 0;
			std::memcpy(&imm, p + 1, sizeof(imm));
			if (imm == targetVa) {
				refs.push_back(rva);
			}
			continue;
		}
		if (i + x86::kAbsIndImm32InsnSize <= textSpan && p[0] == 0xFF && p[1] == 0x35) {
			std::uint32_t imm = 0;
			std::memcpy(&imm, p + 2, sizeof(imm));
			if (imm == targetVa) {
				refs.push_back(rva);
			}
		}
	}
	return refs;
}

std::uint32_t exe_decode_near_call_rva(const ExeImageInfo& exe, std::uint32_t callRva) {
	const uintptr_t target = call_target_at(exe.base + callRva);
	if (target == 0) {
		return 0;
	}
	return exe_va_to_rva(exe, target);
}

std::uint32_t exe_guess_function_start_rva(const ExeImageInfo& exe, std::uint32_t siteRva) {
	RvaRange text{};
	if (!exe_pe_section_rva_range(exe, ExePeSection::Text, &text) || !text.contains_rva_bytes(siteRva, 1)) {
		return 0;
	}
	const std::uint32_t wantBegin = (siteRva > x86::kFunctionGuessWalkbackBytes)
		? (siteRva - x86::kFunctionGuessWalkbackBytes)
		: text.begin;
	RvaRange walk{};
	if (!exe_clip_section_range(exe, ExePeSection::Text, wantBegin, siteRva + 1, &walk)) {
		return 0;
	}
	const std::uint32_t minRva = walk.begin;
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	std::uint32_t rva = siteRva;
	while (true) {
		if (exe_rva_readable(exe, rva, x86::kFunctionGuessPrologueReadableBytes)) {
			if (exe_match_seh_routine(exe, rva)) {
				return rva;
			}
			const std::uint8_t* p = base + rva;
			if (p[0] == x86::kOpPushEbp && p[1] == x86::kOpMov && p[2] == x86::kModrmMovEbpEsp) {
				return rva;
			}
			if (p[0] == x86::kOpPushEsi && p[1] == x86::kOpMov
			    && (p[2] == x86::kModrmMovEsiEcx || p[2] == x86::kModrmMovEsiDh)) {
				return rva;
			}
			if (p[0] == x86::kOpPushImm8 && p[1] == x86::kImm8MinusOne) {
				bool skip = false;
				if (rva >= x86::kBytesBeforeEmbeddedPrologue) {
					const std::uint8_t* pre = p - x86::kBytesBeforeEmbeddedPrologue;
					if (pre[0] == x86::kOpPushEbp && pre[1] == x86::kOpMov && pre[2] == x86::kModrmMovEbpEsp) {
						skip = true;
					}
				}
				if (!skip) {
					return rva;
				}
			}
		}
		if (rva <= minRva) {
			break;
		}
		--rva;
	}
	return 0;
}

bool exe_text_body_calls_va(const ExeImageInfo& exe, std::uint32_t funcStartRva, std::size_t maxScanBytes,
	std::uintptr_t targetVa) {
	if (targetVa == 0 || maxScanBytes == 0) {
		return false;
	}
	RvaRange scan{};
	if (!exe_clip_section_span(exe, ExePeSection::Text, funcStartRva, static_cast<std::uint32_t>(maxScanBytes),
	        &scan)) {
		return false;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	for (std::uint32_t rva = scan.begin; rva + x86::kNearCallSize <= scan.end; ++rva) {
		if (base[rva] != x86::kOpNearCall) {
			continue;
		}
		const uintptr_t callVa = exe.base + rva;
		if (call_target_at(callVa) == targetVa) {
			return true;
		}
	}
	return false;
}