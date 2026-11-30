// Unit tests for PetriNet, compiled and run on a PC (no Arduino needed).
//
//   g++ -std=c++11 -Wall -I src src/PetriNetLib.cpp extras/test/tests.cpp -o tests && ./tests
//
// or with CMake: see extras/test/CMakeLists.txt

#include <cstdio>
#include "PetriNetLib.h"

static int failures = 0;
static int checks = 0;

#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
	std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static bool allow = false;
static bool Allow() { return allow; }

static int actionCalls = 0;
static void CountAction() { actionCalls++; }

static void runAll();

int main()
{
	runAll();
	std::printf("\n%d checks, %d failures\n", checks, failures);
	return failures == 0 ? 0 : 1;
}

// --------------------------------------------------------------------------

static void FiresWhenEnabledAndConditionTrue()
{
	static const uint8_t in[] = { 0 };
	static const uint8_t out[] = { 1 };
	PetriNet net(2, 1);
	net.SetTransition(0, in, 1, out, 1, Allow);
	net.SetMarkup(0, 1);

	allow = false;
	CHECK(net.Update() == false);
	CHECK(net.GetMarkup(0) == 1 && net.GetMarkup(1) == 0);

	allow = true;
	CHECK(net.Update() == true);
	CHECK(net.GetMarkup(0) == 0 && net.GetMarkup(1) == 1);

	// No marks left in the input place: nothing to do
	CHECK(net.Update() == false);
}

static void ActionIsOptionalAndCalledOncePerFiring()
{
	static const uint8_t in[] = { 0 };
	static const uint8_t out[] = { 1 };
	PetriNet net(2, 2);
	net.SetTransition(0, in, 1, out, 1, Allow);                // no action (used to fail to compile)
	net.SetTransition(1, out, 1, in, 1, Allow, CountAction);
	net.SetMarkup(0, 1);
	allow = true;
	actionCalls = 0;

	net.Update();   // T0: 0 -> 1
	CHECK(actionCalls == 0);
	net.Update();   // T1: 1 -> 0
	CHECK(actionCalls == 1);
	CHECK(net.GetMarkup(0) == 1);
}

static void NullConditionMeansAlwaysTrue()
{
	static const uint8_t in[] = { 0 };
	static const uint8_t out[] = { 1 };
	PetriNet net(2, 1);
	net.SetTransition(0, in, 1, out, 1);
	net.SetMarkup(0, 1);
	CHECK(net.Update());
	CHECK(net.GetMarkup(1) == 1);
}

static void UnconfiguredTransitionsAreIgnored()
{
	static const uint8_t in[] = { 0 };
	static const uint8_t out[] = { 1 };
	PetriNet net(2, 5);   // only transition 2 is configured
	net.SetTransition(2, in, 1, out, 1);
	net.SetMarkup(0, 1);
	CHECK(net.Update());
	CHECK(net.Update() == false);
	CHECK(net.GetMarkup(1) == 1);
}

static void SynchronizationNeedsEveryInput()
{
	static const uint8_t in[] = { 0, 1 };
	static const uint8_t out[] = { 2 };
	PetriNet net(3, 1);
	net.SetTransition(0, in, 2, out, 1);

	net.SetMarkup(0, 1);
	CHECK(net.Update() == false);
	net.SetMarkup(1, 1);
	CHECK(net.Update());
	CHECK(net.GetMarkup(0) == 0 && net.GetMarkup(1) == 0 && net.GetMarkup(2) == 1);
}

static void ForkPutsOneMarkInEachOutput()
{
	static const uint8_t in[] = { 0 };
	static const uint8_t out[] = { 1, 2, 3 };
	PetriNet net(4, 1);
	net.SetTransition(0, in, 1, out, 3);
	net.SetMarkup(0, 1);
	net.Update();
	CHECK(net.GetMarkup(1) == 1 && net.GetMarkup(2) == 1 && net.GetMarkup(3) == 1);
}

static void ConflictFirstTransitionWins()
{
	// Two transitions share the same input place with a single mark
	static const uint8_t in[] = { 0 };
	static const uint8_t outA[] = { 1 };
	static const uint8_t outB[] = { 2 };
	PetriNet net(3, 2);
	net.SetTransition(0, in, 1, outA, 1);
	net.SetTransition(1, in, 1, outB, 1);
	net.SetMarkup(0, 1);
	net.Update();
	CHECK(net.GetMarkup(0) == 0);
	CHECK(net.GetMarkup(1) == 1);
	CHECK(net.GetMarkup(2) == 0);
}

static void NewMarksWaitForNextUpdate()
{
	// Chain 0 -> 1 -> 2: one Update() moves the mark one step only
	static const uint8_t p0[] = { 0 };
	static const uint8_t p1[] = { 1 };
	static const uint8_t p2[] = { 2 };
	PetriNet net(3, 2);
	net.SetTransition(0, p0, 1, p1, 1);
	net.SetTransition(1, p1, 1, p2, 1);
	net.SetMarkup(0, 1);
	net.Update();
	CHECK(net.GetMarkup(1) == 1 && net.GetMarkup(2) == 0);
	net.Update();
	CHECK(net.GetMarkup(1) == 0 && net.GetMarkup(2) == 1);
}

static void SeveralMarksFireSeveralTransitions()
{
	static const uint8_t in[] = { 0 };
	static const uint8_t outA[] = { 1 };
	static const uint8_t outB[] = { 2 };
	PetriNet net(3, 2);
	net.SetTransition(0, in, 1, outA, 1);
	net.SetTransition(1, in, 1, outB, 1);
	net.SetMarkup(0, 2);
	net.Update();
	CHECK(net.GetMarkup(0) == 0 && net.GetMarkup(1) == 1 && net.GetMarkup(2) == 1);
}

static void MarksSaturateAt255()
{
	static const uint8_t out[] = { 0 };
	PetriNet net(1, 1);
	net.SetTransition(0, nullptr, 0, out, 1);   // source transition: always fires
	net.SetMarkup(0, 254);
	net.Update();
	CHECK(net.GetMarkup(0) == 255);
	net.Update();
	CHECK(net.GetMarkup(0) == 255);
}

static void OutOfRangeIsSafe()
{
	static const uint8_t in[] = { 7 };   // place 7 does not exist
	static const uint8_t out[] = { 0 };
	PetriNet net(2, 1);
	net.SetMarkup(9, 1);
	CHECK(net.GetMarkup(9) == 0);
	net.SetTransition(5, in, 1, out, 1);   // ignored
	net.SetTransition(0, in, 1, out, 1);
	CHECK(net.Update() == false);
	CHECK(net.GetMarkup(0) == 0);
}

static void ChangeInputsWithCount()
{
	static const uint8_t one[] = { 0 };
	static const uint8_t two[] = { 0, 1 };
	static const uint8_t out[] = { 2 };
	PetriNet net(3, 1);
	net.SetTransition(0, one, 1, out, 1);
	net.SetTransitionInputs(0, two, 2);
	net.SetMarkup(0, 1);
	CHECK(net.Update() == false);   // now needs place 1 too
	net.SetMarkup(1, 1);
	CHECK(net.Update());
	CHECK(net.GetMarkup(2) == 1);
}

static void ClearMarksEmptiesEveryPlace()
{
	PetriNet net(3, 0);
	net.SetMarkup(0, 3);
	net.SetMarkup(2, 1);
	net.ClearMarks();
	CHECK(net.GetMarkup(0) == 0 && net.GetMarkup(1) == 0 && net.GetMarkup(2) == 0);
	CHECK(net.GetNumStates() == 3 && net.GetNumTransitions() == 0);
}

static void runAll()
{
	FiresWhenEnabledAndConditionTrue();
	ActionIsOptionalAndCalledOncePerFiring();
	NullConditionMeansAlwaysTrue();
	UnconfiguredTransitionsAreIgnored();
	SynchronizationNeedsEveryInput();
	ForkPutsOneMarkInEachOutput();
	ConflictFirstTransitionWins();
	NewMarksWaitForNextUpdate();
	SeveralMarksFireSeveralTransitions();
	MarksSaturateAt255();
	OutOfRangeIsSafe();
	ChangeInputsWithCount();
	ClearMarksEmptiesEveryPlace();
}
