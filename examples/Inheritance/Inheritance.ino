// Inheritance: the same net as the Synchronization example, packaged in a class.
//
// Deriving from PetriNet keeps the whole definition of the net (places,
// arcs and initial marking) in one place, and loop() stays tiny.
//
// Open the Serial Monitor (9600 baud) and send 'A' or 'B'.
// See the Synchronization example for a drawing of the net.

#include "PetriNetLib.h"

enum Event { None, EventA, EventB };
Event event = None;

// Timeout for T6
unsigned long timerStart;
bool timerOn = false;
void startTimer() { timerOn = true; timerStart = millis(); }
void stopTimer()  { timerOn = false; }
bool timerExpired() { return timerOn && millis() - timerStart >= 5000; }

bool isA()    { return event == EventA; }
bool isB()    { return event == EventB; }
bool isAorB() { return event != None; }

class TwoStations : public PetriNet
{
public:
	enum Place { SA0, SA1, SA2, SA3, SB0, SB1, SB2, SB3, NumPlaces };

	TwoStations() : PetriNet(NumPlaces, 7)
	{
		static const uint8_t t0In[] = { SA0, SB0 };  static const uint8_t t0Out[] = { SA1, SB1 };
		static const uint8_t t1In[] = { SA1 };       static const uint8_t t1Out[] = { SA2 };
		static const uint8_t t2In[] = { SA2, SB2 };  static const uint8_t t2Out[] = { SA3, SB3 };
		static const uint8_t t3In[] = { SA3 };       static const uint8_t t3Out[] = { SA0 };
		static const uint8_t t4In[] = { SB1 };       static const uint8_t t4Out[] = { SB2 };
		static const uint8_t t5In[] = { SB3 };       static const uint8_t t5Out[] = { SB0 };
		static const uint8_t t6In[] = { SB2 };       static const uint8_t t6Out[] = { SB1 };

		SetTransition(0, t0In, 2, t0Out, 2, isAorB);
		SetTransition(1, t1In, 1, t1Out, 1, isA);
		SetTransition(2, t2In, 2, t2Out, 2, isAorB, stopTimer);
		SetTransition(3, t3In, 1, t3Out, 1, isA);
		SetTransition(4, t4In, 1, t4Out, 1, isB, startTimer);
		SetTransition(5, t5In, 1, t5Out, 1, isB);
		SetTransition(6, t6In, 1, t6Out, 1, timerExpired, stopTimer);

		SetMarkup(SA0, 1);
		SetMarkup(SB0, 1);
	}

	void Print() const
	{
		Serial.print("A: ");
		for (uint8_t p = SA0; p <= SA3; p++) Serial.print(GetMarkup(p));
		Serial.print("   B: ");
		for (uint8_t p = SB0; p <= SB3; p++) Serial.print(GetMarkup(p));
		Serial.println();
	}
};

TwoStations stations;

void setup()
{
	Serial.begin(9600);
	stations.Print();
}

void loop()
{
	event = None;
	if (Serial.available())
	{
		char c = Serial.read();
		if (c == 'A' || c == 'a') event = EventA;
		if (c == 'B' || c == 'b') event = EventB;
	}

	if (stations.Update())
		stations.Print();
}
