#include "MosfetSwitch.h"

MosfetSwitch::MosfetSwitch(uint8_t ctrlPin)
    : _ctrlPin(ctrlPin), _state(false)
{ }

void MosfetSwitch::begin() {
    pinMode(_ctrlPin, OUTPUT);
    turnOff();   // safe default — charging disabled until explicitly enabled
}

void MosfetSwitch::turnOn() {
    digitalWrite(_ctrlPin, HIGH);
    _state = true;
}

void MosfetSwitch::turnOff() {
    digitalWrite(_ctrlPin, LOW);
    _state = false;
}

bool MosfetSwitch::isOn() const {
    return _state;
}
