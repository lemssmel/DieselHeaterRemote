#pragma once
#include <cstdint>

// Copy to heater_codes.hpp and fill in the original remote's codes.
// Git ignores heater_codes.hpp. Never put the codes in this file.
//
// A code is 33 bits, written as rtl_433 shows it: nine hex digits, where the last three bits are 0.
// 0 means the code is missing, and the program then refuses to transmit.
constexpr uint64_t CodeOnOff = 0;
constexpr uint64_t CodeM = 0;
constexpr uint64_t CodeUp = 0;
constexpr uint64_t CodeDown = 0;
