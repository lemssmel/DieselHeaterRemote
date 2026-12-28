// Logs the heater's data line as CSV. Never transmits on it.
// Lines that start with # are messages.
#include <Arduino.h>
#include <driver/gpio.h>

#include "frame_splitter.hpp"
#include "pins.hpp"

#ifndef DATALOG_BAUD
#define DATALOG_BAUD 25000
#endif
#ifndef DATALOG_INVERT
#define DATALOG_INVERT 0
#endif

namespace {
// Silence that ends a message: five characters of ten bits, 2 ms at 25,000 baud.
constexpr uint32_t GapUs = 50000000UL / DATALOG_BAUD;
constexpr uint32_t ReportMs = 5000;

FrameSplitter frames(GapUs);
volatile uint32_t lineErrors = 0; // Framing and break errors: wrong speed, polarity or wiring
volatile uint32_t lostData = 0;

void onError(hardwareSerial_error_t error) {
    if (error == UART_BUFFER_FULL_ERROR || error == UART_FIFO_OVF_ERROR) lostData = lostData + 1;
    else lineErrors = lineErrors + 1;
}

void printFrame() {
    static uint32_t previous = 0;
    const uint32_t now = millis();
    char line[40 + FrameSplitter::Capacity * 3];
    int length = snprintf(line, sizeof line, "%lu,%lu,%u,", (unsigned long)now,
                          (unsigned long)(now - previous), unsigned(frames.size()));
    for (size_t i = 0; i < frames.size(); ++i)
        length += snprintf(line + length, sizeof line - length, i ? " %02X" : "%02X", frames.data()[i]);
    Serial.println(line);
    previous = now;
}
} // namespace

void setup() {
    Serial.setTxBufferSize(4096); // Printing must not delay reception.
    Serial.begin(115200);

    Serial1.setRxBufferSize(1024);
    Serial1.onReceiveError(onError);
    // Transmit pin -1: the serial port gets no output.
    Serial1.begin(DATALOG_BAUD, SERIAL_8N1, PinHeaterData, -1, DATALOG_INVERT);
    Serial1.setRxFIFOFull(1); // One character at a time, so that the gaps are visible.
    // The built-in pull-up would raise the low level after the voltage divider too much.
    gpio_set_pull_mode(gpio_num_t(PinHeaterData), GPIO_FLOATING);

    delay(2000); // Time for the computer to open the serial port.
    while (Serial1.available()) Serial1.read();
    Serial.printf("# DieselHeaterRemote datalog. %d baud, 8N1, %s\n", DATALOG_BAUD,
                  DATALOG_INVERT ? "inverted" : "normal");
    Serial.println("time_ms,since_last_ms,length,data");
}

void loop() {
    if (frames.ready(micros())) {
        printFrame();
        frames.clear();
    }
    if (Serial1.available()) frames.add(uint8_t(Serial1.read()), micros());

    static uint32_t lastReport = 0, reportedErrors = 0, reportedLost = 0;
    if (millis() - lastReport < ReportMs) return;
    lastReport = millis();
    const uint32_t errors = lineErrors, lost = lostData;
    if (errors != reportedErrors)
        Serial.printf("# %lu receive errors. Check speed, polarity and wiring.\n",
                      (unsigned long)(errors - reportedErrors));
    if (lost != reportedLost) Serial.println("# Data was lost.");
    reportedErrors = errors;
    reportedLost = lost;
}
