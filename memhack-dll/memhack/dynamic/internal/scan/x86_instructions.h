#ifndef DYNAMIC_SCAN_X86_INSTRUCTIONS_H
#define DYNAMIC_SCAN_X86_INSTRUCTIONS_H

#include <cstdint>

namespace dynamic::scan::x86 {

constexpr std::uint8_t kOpNearCall = 0xE8;
constexpr std::uint8_t kOpPushImm8 = 0x6A;
constexpr std::uint8_t kOpPushImm32 = 0x68;
constexpr std::uint8_t kOpPushEax = 0x50;
constexpr std::uint8_t kOpNearJccRel32 = 0x0F;
constexpr std::uint8_t kOpLea = 0x8D;
constexpr std::uint8_t kOpTest = 0x84;
constexpr std::uint8_t kOpMov = 0x8B;
constexpr std::uint8_t kOpAdd = 0x83;
constexpr std::uint8_t kOpTestGpr32 = 0x85;
constexpr std::uint8_t kOpMovEcxImm32 = 0xB9;
constexpr std::uint8_t kOpPushEbp = 0x55;
constexpr std::uint8_t kOpPushEsi = 0x56;

constexpr std::uint8_t kImm8MinusOne = 0xFF;
constexpr std::uint8_t kModrmMovEbpEsp = 0xEC;
constexpr std::uint8_t kModrmMovEsiEcx = 0xF1;
constexpr std::uint8_t kModrmMovEsiDh = 0xF6;
constexpr std::uint8_t kModrmMovEaxToCl = 0xCC;

constexpr std::uint32_t kMovEcxImm32InsnSize = 5;
constexpr std::uint32_t kFunctionGuessWalkbackBytes = 0x1000u;
constexpr std::uint32_t kFunctionGuessPrologueReadableBytes = 16u;
constexpr std::uint32_t kBytesBeforeEmbeddedPrologue = 3u;

constexpr std::uint32_t kImm32Size = 4;
constexpr std::uint32_t kNearCallSize = 1 + kImm32Size;
constexpr std::uint32_t kPushImm8Size = 2;
constexpr std::uint32_t kPushImm32Size = 1 + kImm32Size;
constexpr std::uint32_t kAbsIndImm32InsnSize = 6;

constexpr std::uint32_t kJneRel32AfterTestAlAlInsnSize = 8;

constexpr std::uint32_t kMinRangeSpanImm32 = kImm32Size;
constexpr std::uint32_t kMinRangeSpanNearCall = kNearCallSize;
constexpr std::uint32_t kMinRangeSpanPushImm8ThenNearCall = kPushImm8Size + kNearCallSize;
constexpr std::uint32_t kMinRangeSpanPushRegThenNearCall = 1 + kNearCallSize;

constexpr std::uint32_t kBytesAfterNearCallSite = kNearCallSize;
constexpr std::uint32_t kReadableBytesAfterNearCall = 8;

constexpr std::uint32_t kLeaModrmMinBytes = 3;
constexpr std::uint32_t kLeaDisp32EncodingBytes = 6;

constexpr std::uint32_t kTestAlEncodingBytes = 2;

constexpr std::uint8_t kTestModrmAlAl = 0xC0;
constexpr std::uint8_t kTestModrmAlBl = 0xC3;
constexpr std::uint8_t kTestModrmAlDb = 0xDB;

constexpr std::uint8_t kMovEaxToEdi = 0xF8;
constexpr std::uint8_t kMovEaxToEsi = 0xF0;
constexpr std::uint8_t kMovEaxToEbx = 0xD8;
constexpr std::uint8_t kMovEaxToEcx = 0xC8;

} // namespace dynamic::scan::x86

#endif