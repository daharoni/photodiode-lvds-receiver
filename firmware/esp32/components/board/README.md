# board

Status: PROPOSED; compiles (ESP-IDF v5.5.5, esp32c6, 2026-10-12, built against stand-in headers for the other agent's components); not run on hardware.

`board_time.h` (`ticks_at_least_1()`, review finding 1). Pin map (`board_pins.h`, README s.1, incl. the DAC_HV transfer constants since decision 19: 50.33 V at 0xFFF, 41.29 mV per code, derived there from the resistor values), I2C master bus and mutex, bus recovery and probe (`board_i2c.h`). The drivers take the bus mutex themselves; callers must not hold it.
