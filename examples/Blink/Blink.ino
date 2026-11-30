// Blink: the smallest possible Petri net.
//
// Two places (LED on, LED off) and two transitions that move a single mark
// between them every 500 ms. No delay(): loop() stays free for other work.
//
//   (On) --T0 [500 ms]--> (Off) --T1 [500 ms]--> (On) ...

#include "PetriNetLib.h"

enum Place { On, Off };
enum Transition { TurnOff, TurnOn };

PetriNet net(2, 2);   // 2 places, 2 transitions

// Each transition moves the mark from one place to the other.
// Arrays must outlive the net: make them global or static.
const uint8_t onPlace[]  = { On };
const uint8_t offPlace[] = { Off };

unsigned long lastChange = 0;

bool halfSecondPassed() { return millis() - lastChange >= 500; }

void ledOn()  { digitalWrite(LED_BUILTIN, HIGH); lastChange = millis(); }
void ledOff() { digitalWrite(LED_BUILTIN, LOW);  lastChange = millis(); }

void setup()
{
  pinMode(LED_BUILTIN, OUTPUT);

  //                 transition  inputs  n   outputs   n   condition          action
  net.SetTransition(TurnOff,    onPlace, 1, offPlace, 1, halfSecondPassed, ledOff);
  net.SetTransition(TurnOn,     offPlace, 1, onPlace, 1, halfSecondPassed, ledOn);

  net.SetMarkup(On, 1);   // initial state: one mark in "On"
  ledOn();
}

void loop()
{
  net.Update();
}
