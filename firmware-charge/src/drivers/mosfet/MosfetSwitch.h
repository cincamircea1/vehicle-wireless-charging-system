#pragma once

#include <Arduino.h>

/**
 * MOSFET E-Switch module driver (optocoupler-isolated).
 *
 * Control signal: 3-12V → optocoupler LED → MOSFET gate.
 * GPIO HIGH = switch CLOSED (conducting), GPIO LOW = switch OPEN.
 */
class MosfetSwitch {
public:
    /**
     * @param ctrlPin  GPIO connected to the module control input (SIG / IN).
     */
    explicit MosfetSwitch(uint8_t ctrlPin);

    /** Configure the control pin as OUTPUT and turn the switch OFF. */
    void begin();

    /** Close the switch — charging path is connected. */
    void turnOn();

    /** Open the switch — charging path is disconnected. */
    void turnOff();

    /** @return true if the switch is currently ON (conducting). */
    bool isOn() const;

private:
    uint8_t _ctrlPin;
    bool    _state;   // true = ON
};
