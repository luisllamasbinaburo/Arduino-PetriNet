// Synchronization: two stations that work on their own but must meet.
//
// Station A cycles through places SA0 -> SA1 -> SA2 -> SA3 -> SA0.
// Station B cycles through places SB0 -> SB1 -> SB2 -> SB3 -> SB0.
// T0 and T2 need a mark in BOTH stations, so neither can go past them alone.
// Station B also has a timeout: if it waits in SB2 for more than 5 s,
// it goes back to SB1 (T6).
//
//                   T0            T1             T2            T3
//   Station A  SA0 ─┐┌─> SA1 ─────────> SA2 ─┐┌─> SA3 ─────────> SA0
//                   ││                       ││
//   Station B  SB0 ─┘└─> SB1 ─────────> SB2 ─┘└─> SB3 ─────────> SB0
//                         ^     T4       │                 T5
//                         └──────────────┘
//                         T6 (5 s timeout)
//
// Open the Serial Monitor (9600 baud) and send:
//   'A' -> event A: fires T0, T1, T2, T3 when they are enabled
//   'B' -> event B: fires T0, T2, T4, T5 when they are enabled
// Each line shows the marks of station A, then station B.

#include "PetriNetLib.h"

enum Place { SA0, SA1, SA2, SA3, SB0, SB1, SB2, SB3, NumPlaces };
enum Event { None, EventA, EventB };

Event event = None;

PetriNet petriNet(NumPlaces, 7);

// Inputs and outputs of each transition (must outlive the net)
const uint8_t t0In[] = { SA0, SB0 };  const uint8_t t0Out[] = { SA1, SB1 };
const uint8_t t1In[] = { SA1 };       const uint8_t t1Out[] = { SA2 };
const uint8_t t2In[] = { SA2, SB2 };  const uint8_t t2Out[] = { SA3, SB3 };
const uint8_t t3In[] = { SA3 };       const uint8_t t3Out[] = { SA0 };
const uint8_t t4In[] = { SB1 };       const uint8_t t4Out[] = { SB2 };
const uint8_t t5In[] = { SB3 };       const uint8_t t5Out[] = { SB0 };
const uint8_t t6In[] = { SB2 };       const uint8_t t6Out[] = { SB1 };

// Timeout for T6
unsigned long timerStart;
bool timerOn = false;

void startTimer() { timerOn = true; timerStart = millis(); }
void stopTimer()  { timerOn = false; }
bool timerExpired() { return timerOn && millis() - timerStart >= 5000; }

bool isA()     { return event == EventA; }
bool isB()     { return event == EventB; }
bool isAorB()  { return event != None; }

void printMarkup()
{
  Serial.print("A: ");
  for (uint8_t p = SA0; p <= SA3; p++) Serial.print(petriNet.GetMarkup(p));
  Serial.print("   B: ");
  for (uint8_t p = SB0; p <= SB3; p++) Serial.print(petriNet.GetMarkup(p));
  Serial.println();
}

void setup()
{
  Serial.begin(9600);

  petriNet.SetTransition(0, t0In, 2, t0Out, 2, isAorB, []() { Serial.println("T0 fired"); });
  petriNet.SetTransition(1, t1In, 1, t1Out, 1, isA,    []() { Serial.println("T1 fired"); });
  petriNet.SetTransition(2, t2In, 2, t2Out, 2, isAorB, []() { Serial.println("T2 fired"); stopTimer(); });
  petriNet.SetTransition(3, t3In, 1, t3Out, 1, isA,    []() { Serial.println("T3 fired"); });
  petriNet.SetTransition(4, t4In, 1, t4Out, 1, isB,    []() { Serial.println("T4 fired"); startTimer(); });
  petriNet.SetTransition(5, t5In, 1, t5Out, 1, isB,    []() { Serial.println("T5 fired"); });
  petriNet.SetTransition(6, t6In, 1, t6Out, 1, timerExpired,
                                                       []() { Serial.println("T6 timeout"); stopTimer(); });

  // Initial marking: both stations at the start
  petriNet.SetMarkup(SA0, 1);
  petriNet.SetMarkup(SB0, 1);

  printMarkup();
}

void loop()
{
  event = readEvent();

  if (petriNet.Update())
    printMarkup();
}

Event readEvent()
{
  if (!Serial.available()) return None;

  switch (Serial.read())
  {
    case 'A': case 'a': return EventA;
    case 'B': case 'b': return EventB;
    default: return None;
  }
}
