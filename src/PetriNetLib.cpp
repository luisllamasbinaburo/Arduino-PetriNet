/***************************************************
Copyright (c) 2017 Luis Llamas
(www.luisllamas.es)

Licensed under the Apache License, Version 2.0 (the "License"); you may not use this file except in compliance with the License. You may obtain a copy of the License at http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software distributed under the License is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. See the License for the specific language governing permissions and limitations under the License
****************************************************/

#include "PetriNetLib.h"

PetriNet::PetriNet(uint8_t numStates, uint8_t numTransitions)
{
	_numStates = numStates;
	_numTransitions = numTransitions;

	_transitions = new Transition[numTransitions];
	_markup = new uint8_t[numStates];
	_prevMarkup = new uint8_t[numStates];

	// Transitions start empty (no inputs, no outputs): Update() ignores them
	// until they are configured with SetTransition().
	for (uint8_t index = 0; index < _numTransitions; index++)
	{
		_transitions[index].NumInputs = 0;
		_transitions[index].NumOutputs = 0;
		_transitions[index].Inputs = nullptr;
		_transitions[index].Outputs = nullptr;
		_transitions[index].Condition = nullptr;
		_transitions[index].Action = nullptr;
		_transitions[index].IsEnable = false;
	}

	ClearMarks();
}

PetriNet::~PetriNet()
{
	delete[] _transitions;
	delete[] _markup;
	delete[] _prevMarkup;
}

void PetriNet::ClearMarks()
{
	for (uint8_t index = 0; index < _numStates; index++)
		_markup[index] = 0;
}

bool PetriNet::Update()
{
	if (!isUpdateRequired()) return false;

	// Transitions compete for marks: _prevMarkup tracks the marks still
	// available in this step, so two transitions cannot consume the same mark,
	// and marks produced in this step can only be used in the next one.
	memcpy(_prevMarkup, _markup, _numStates * sizeof(uint8_t));

	bool fired = false;
	for (uint8_t index = 0; index < _numTransitions; index++)
	{
		Transition& tran = _transitions[index];
		if (tran.IsEnable && isEnabled(tran, _prevMarkup))
		{
			removeMarks(tran, _markup);
			removeMarks(tran, _prevMarkup);
			addMarks(tran, _markup);
			fired = true;
			if (tran.Action != nullptr) tran.Action();
		}
	}
	return fired;
}

void PetriNet::SetTransition(uint8_t transition,
	const uint8_t* inputs, uint8_t numInputs,
	const uint8_t* outputs, uint8_t numOutputs,
	PetriNetCondition condition, PetriNetAction action)
{
	if (transition >= _numTransitions) return;

	_transitions[transition].NumInputs = inputs != nullptr ? numInputs : 0;
	_transitions[transition].NumOutputs = outputs != nullptr ? numOutputs : 0;
	_transitions[transition].Inputs = inputs;
	_transitions[transition].Outputs = outputs;
	_transitions[transition].Condition = condition;
	_transitions[transition].Action = action;
}

void PetriNet::SetTransitionInputs(uint8_t transition, const uint8_t* inputs)
{
	if (transition >= _numTransitions) return;
	SetTransitionInputs(transition, inputs, _transitions[transition].NumInputs);
}

void PetriNet::SetTransitionInputs(uint8_t transition, const uint8_t* inputs, uint8_t numInputs)
{
	if (transition >= _numTransitions) return;
	_transitions[transition].Inputs = inputs;
	_transitions[transition].NumInputs = inputs != nullptr ? numInputs : 0;
}

void PetriNet::SetTransitionOutputs(uint8_t transition, const uint8_t* outputs)
{
	if (transition >= _numTransitions) return;
	SetTransitionOutputs(transition, outputs, _transitions[transition].NumOutputs);
}

void PetriNet::SetTransitionOutputs(uint8_t transition, const uint8_t* outputs, uint8_t numOutputs)
{
	if (transition >= _numTransitions) return;
	_transitions[transition].Outputs = outputs;
	_transitions[transition].NumOutputs = outputs != nullptr ? numOutputs : 0;
}

void PetriNet::SetTransitionAction(uint8_t transition, PetriNetAction action)
{
	if (transition >= _numTransitions) return;
	_transitions[transition].Action = action;
}

void PetriNet::SetTransitionCondition(uint8_t transition, PetriNetCondition condition)
{
	if (transition >= _numTransitions) return;
	_transitions[transition].Condition = condition;
}

void PetriNet::SetMarkup(uint8_t state, uint8_t marks)
{
	if (state >= _numStates) return;
	_markup[state] = marks;
}

uint8_t PetriNet::GetMarkup(uint8_t state) const
{
	if (state >= _numStates) return 0;
	return _markup[state];
}

bool PetriNet::isUpdateRequired()
{
	bool updateRequired = false;
	for (uint8_t index = 0; index < _numTransitions; index++)
	{
		Transition& tran = _transitions[index];
		tran.IsEnable = false;

		// A transition with no inputs and no outputs was never configured.
		if (tran.NumInputs == 0 && tran.NumOutputs == 0) continue;

		if (isEnabled(tran, _markup) && (tran.Condition == nullptr || tran.Condition()))
		{
			tran.IsEnable = true;
			updateRequired = true;
		}
	}
	return updateRequired;
}

bool PetriNet::isEnabled(const Transition& tran, const uint8_t markup[]) const
{
	for (uint8_t index = 0; index < tran.NumInputs; index++)
	{
		uint8_t place = tran.Inputs[index];
		if (place >= _numStates || markup[place] < 1)
			return false;
	}
	return true;
}

void PetriNet::addMarks(const Transition& tran, uint8_t markup[]) const
{
	for (uint8_t index = 0; index < tran.NumOutputs; index++)
	{
		uint8_t place = tran.Outputs[index];
		if (place < _numStates && markup[place] < 255)
			markup[place]++;
	}
}

void PetriNet::removeMarks(const Transition& tran, uint8_t markup[]) const
{
	for (uint8_t index = 0; index < tran.NumInputs; index++)
	{
		uint8_t place = tran.Inputs[index];
		if (place < _numStates && markup[place] > 0)
			markup[place]--;
	}
}
