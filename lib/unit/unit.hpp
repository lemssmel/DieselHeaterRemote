#pragma once
#include <cstdint>

#include "model.hpp"

// Värmarenhetens logik: vad gör värmaren, och när får originalkontrollens ON/OFF sändas?
// Ingen hårdvara, så allt går att testa på datorn.
namespace unit {

struct Sample {
    float amps = NAN, exhaustC = NAN;
};

// ALLA VÄRDEN ÄR PRELIMINÄRA och ska bestämmas från loggar av den riktiga värmaren.
struct Limits {
    float activeAmps = 0.5f;    // Mer än så: värmaren arbetar
    float litC = 60;            // Avgaserna är minst så varma när den har tänt
    float litRiseC = 40;        // och har stigit minst så mycket under starten
    float hotC = 120;           // Ingen ström när avgaserna är varmare än så är ett fel
    float reheatC = 25;         // Så mycket stigning under nedkylning betyder att den går igen
    float changeAmps = 0.4f;    // Så stor ändring räknas som en reaktion på stopp
    uint32_t onMs = 3000;       // Så länge ska strömmen vara hög
    uint32_t offMs = 5000;      // eller låg innan det räknas
    uint32_t sensorMs = 5000;   // Så länge får mätvärden saknas
    uint32_t observeMs = 30000; // Tid att bedöma en värmare som redan är igång
    uint32_t startMs = 600000;  // Längsta tid för en start
    uint32_t reactMs = 1000;    // Så länge ska en reaktion synas
    uint32_t firstMs = 3000;    // Väntan efter första trycket. Måste vara kortare än skärmen är tänd
    uint32_t secondMs = 15000;  // Väntan efter andra trycket
    uint32_t quietMs = 20000;   // Paus efter ett kommando, så att skärmen säkert är släckt igen
};

class Unit {
public:
    explicit Unit(const Limits &limits = Limits()) : limits_(limits) {}

    // Anropas flera gånger i sekunden. Sant när ON/OFF ska sändas en gång, nu.
    bool update(const Sample &sample, uint32_t now);
    // Falskt om kommandot inte passar statusen eller om det förra inte är klart.
    bool request(model::Request request, uint32_t now);

    model::Heater state() const { return state_; }
    bool ready() const { return phase_ == Phase::Idle; }

private:
    enum class Phase : uint8_t { Idle, Begin, First, Second, Quiet };

    void enter(model::Heater state, uint32_t now);
    void estimate(const Sample &sample, uint32_t now);
    bool press(const Sample &sample, uint32_t now);
    void next(Phase phase, uint32_t now) { phase_ = phase; phaseAt_ = now; }

    Limits limits_;
    // Status
    model::Heater state_ = model::Heater::Unknown;
    bool started_ = false, missing_ = false, active_ = false, idleInFault_ = false;
    uint32_t enteredAt_ = 0, missingAt_ = 0, activeAt_ = 0;
    float first_ = 0, lowest_ = 0, highest_ = 0; // Avgastemperaturer sedan statusen ändrades
    // Tryck
    Phase phase_ = Phase::Idle;
    model::Request request_ = model::Request::None;
    uint32_t phaseAt_ = 0, reactingAt_ = 0, averagedAt_ = 0;
    bool reacting_ = false, haveAverage_ = false;
    float average_ = 0;
};

} // namespace unit
