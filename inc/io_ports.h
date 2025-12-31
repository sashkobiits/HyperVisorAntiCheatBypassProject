#pragma once
#include <stdint.h>

// --- PORT I/O ---
static inline void OutB(uint16_t port, uint8_t val) {
    __asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint8_t InB(uint16_t port) {
    uint8_t ret;
    __asm__ volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

// --- PC SPEAKER ---
static inline void Beep(int frequency, int duration_ms) {
    // 1. Set Mode
    uint32_t div = 1193180 / frequency;
    OutB(0x43, 0xB6);
    OutB(0x42, (uint8_t)(div));
    OutB(0x42, (uint8_t)(div >> 8));

    // 2. Play
    uint8_t tmp = InB(0x61);
    if (tmp != (tmp | 3)) {
        OutB(0x61, tmp | 3);
    }

    // 3. Wait (Busy Loop approx)
    // 1ms ~ 1000000 cycles on modern CPU? Hard to calibrate without timer.
    // We use a massive loop.
    for (volatile int i = 0; i < duration_ms * 50000; i++) {
        __asm__ volatile ("nop");
    }

    // 4. Stop
    OutB(0x61, tmp & 0xFC);
}
