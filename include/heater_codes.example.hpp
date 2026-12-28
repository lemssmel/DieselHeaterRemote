#pragma once
#include <cstdint>

// Kopiera till heater_codes.hpp och fyll i originalkontrollens koder.
// heater_codes.hpp ignoreras av Git. Lägg aldrig koderna i den här filen.
//
// Koden är 33 bitar, skriven som rtl_433 visar den: nio hexsiffror, där de tre sista bitarna är 0.
// 0 betyder att koden saknas, och då vägrar programmet att sända.
constexpr uint64_t CodeOnOff = 0;
constexpr uint64_t CodeM = 0;
constexpr uint64_t CodeUp = 0;
constexpr uint64_t CodeDown = 0;
