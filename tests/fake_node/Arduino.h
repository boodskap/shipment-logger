// Just enough of Arduino to run the sketch on a computer. Time passes only in delay(), and in the wires.
#pragma once
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { LOW, HIGH };
enum { INPUT, OUTPUT, INPUT_PULLDOWN };
enum { D0 = 0, D6 = 6, D7 = 7, PIN_CHARGING_CURRENT = 22 };
extern uint64_t fakeUs;
inline uint32_t millis() { return static_cast<uint32_t>(fakeUs / 1000); }
void delay(uint32_t ms);
void delayMicroseconds(uint32_t us);
void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t level);
int digitalRead(uint8_t pin);

enum { NRF_GPIO_PIN_PULLDOWN };
void nrf_gpio_cfg_output(uint32_t pin);
void nrf_gpio_cfg_input(uint32_t pin, int pull);
void nrf_gpio_pin_write(uint32_t pin, uint32_t level);
inline void nrf_gpio_pin_set(uint32_t pin) { nrf_gpio_pin_write(pin, 1); }
inline void nrf_gpio_pin_clear(uint32_t pin) { nrf_gpio_pin_write(pin, 0); }
uint32_t nrf_gpio_pin_read(uint32_t pin);

struct FakePower { uint32_t USBREGSTATUS = 0; };
extern FakePower fakePower;
#define NRF_POWER (&fakePower)
#define POWER_USBREGSTATUS_VBUSDETECT_Msk 1u
