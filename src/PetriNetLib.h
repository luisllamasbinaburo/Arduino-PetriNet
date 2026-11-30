/***************************************************
Copyright (c) 2017 Luis Llamas
(www.luisllamas.es)

Licensed under the Apache License, Version 2.0 (the "License"); you may not use this file except in compliance with the License. You may obtain a copy of the License at http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software distributed under the License is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. See the License for the specific language governing permissions and limitations under the License
****************************************************/

#ifndef _PetriNetLib_h
#define _PetriNetLib_h

#ifdef ARDUINO
	#include <Arduino.h>
#else
	#include <stdint.h>
	#include <string.h>
#endif

// A Petri net: places hold marks (tokens), transitions move them.
//
// A transition fires when every input place has at least one mark AND its
// condition returns true. Firing removes one mark from each input place, adds
// one mark to each output place and then calls the transition's action.
class PetriNet
{
public:
	// Condition: returns true when the transition is allowed to fire.
	// A null condition means "always true" (the transition fires as soon as it is enabled).
	typedef bool(*PetriNetCondition)();

	// Action: called right after the transition fires. May be null.
	typedef void(*PetriNetAction)();

	// numStates: number of places (0..numStates-1). numTransitions: number of transitions.
	PetriNet(uint8_t numStates, uint8_t numTransitions);
	~PetriNet();

	// Evaluates every transition and fires the ones that can fire.
	// Returns true if at least one transition fired.
	bool Update();

	// Removes every mark from every place.
	void ClearMarks();

	// Configures a whole transition. The inputs/outputs arrays are NOT copied:
	// they must live as long as the net (use global or static arrays).
	void SetTransition(uint8_t transition,
		const uint8_t* inputs, uint8_t numInputs,
		const uint8_t* outputs, uint8_t numOutputs,
		PetriNetCondition condition = nullptr, PetriNetAction action = nullptr);

	void SetTransitionInputs(uint8_t transition, const uint8_t* inputs);
	void SetTransitionInputs(uint8_t transition, const uint8_t* inputs, uint8_t numInputs);
	void SetTransitionOutputs(uint8_t transition, const uint8_t* outputs);
	void SetTransitionOutputs(uint8_t transition, const uint8_t* outputs, uint8_t numOutputs);
	void SetTransitionAction(uint8_t transition, PetriNetAction action);
	void SetTransitionCondition(uint8_t transition, PetriNetCondition condition);

	// Number of marks of a place (saturates at 255).
	void SetMarkup(uint8_t state, uint8_t marks);
	uint8_t GetMarkup(uint8_t state) const;

	uint8_t GetNumStates() const { return _numStates; }
	uint8_t GetNumTransitions() const { return _numTransitions; }

private:
	struct Transition
	{
		uint8_t NumInputs;
		uint8_t NumOutputs;
		const uint8_t* Inputs;
		const uint8_t* Outputs;
		PetriNetCondition Condition;
		PetriNetAction Action;
		bool IsEnable;
	};

	uint8_t _numStates;
	uint8_t _numTransitions;

	Transition* _transitions;
	uint8_t* _markup;
	uint8_t* _prevMarkup;

	PetriNet(const PetriNet&) = delete;
	PetriNet& operator=(const PetriNet&) = delete;

	bool isUpdateRequired();
	bool isEnabled(const Transition& tran, const uint8_t markup[]) const;
	void addMarks(const Transition& tran, uint8_t markup[]) const;
	void removeMarks(const Transition& tran, uint8_t markup[]) const;
};

#endif
