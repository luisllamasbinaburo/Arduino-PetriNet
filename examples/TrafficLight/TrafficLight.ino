// TrafficLight: a pedestrian crossing.
//
// The light stays green until someone presses the button. The button puts a
// mark in the "Request" place; the light only turns yellow when there is a mark
// in BOTH "Green" and "Request" (synchronization). Then it goes red for a while
// and back to green.
//
//   (Green) + (Request) --T0--> (Yellow) --T1 [2 s]--> (Red) --T2 [5 s]--> (Green)
//
// Wiring (any board):
//   pin 2 -> 220 ohm -> green LED  -> GND
//   pin 3 -> 220 ohm -> yellow LED -> GND
//   pin 4 -> 220 ohm -> red LED    -> GND
//   pin 7 -> push button -> GND      (uses the internal pull-up)

#include "PetriNetLib.h"

const int GREEN_PIN  = 2;
const int YELLOW_PIN = 3;
const int RED_PIN    = 4;
const int BUTTON_PIN = 7;

enum Place { Green, Yellow, Red, Request, NumPlaces };
enum Transition { ToYellow, ToRed, ToGreen, NumTransitions };

PetriNet net(NumPlaces, NumTransitions);

const uint8_t greenAndRequest[] = { Green, Request };
const uint8_t yellow[]          = { Yellow };
const uint8_t red[]             = { Red };
const uint8_t green[]           = { Green };

unsigned long stateStart = 0;
bool elapsed(unsigned long ms) { return millis() - stateStart >= ms; }

void showLight(int pin)
{
  digitalWrite(GREEN_PIN,  pin == GREEN_PIN);
  digitalWrite(YELLOW_PIN, pin == YELLOW_PIN);
  digitalWrite(RED_PIN,    pin == RED_PIN);
  stateStart = millis();
}

void setup()
{
  Serial.begin(9600);
  pinMode(GREEN_PIN, OUTPUT);
  pinMode(YELLOW_PIN, OUTPUT);
  pinMode(RED_PIN, OUTPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  // No condition (nullptr): fires as soon as Green and Request both have a mark
  net.SetTransition(ToYellow, greenAndRequest, 2, yellow, 1, nullptr,
    []() { showLight(YELLOW_PIN); Serial.println("Yellow"); });

  net.SetTransition(ToRed, yellow, 1, red, 1,
    []() { return elapsed(2000); },
    []() { showLight(RED_PIN); Serial.println("Red: pedestrians cross"); });

  net.SetTransition(ToGreen, red, 1, green, 1,
    []() { return elapsed(5000); },
    []() { showLight(GREEN_PIN); Serial.println("Green"); });

  net.SetMarkup(Green, 1);
  showLight(GREEN_PIN);
}

void loop()
{
  // External events become marks. Only one request is remembered at a time.
  if (digitalRead(BUTTON_PIN) == LOW && net.GetMarkup(Request) == 0)
  {
    net.SetMarkup(Request, 1);
    Serial.println("Button pressed");
  }

  net.Update();
}
