// 82nd Medical (MED82_Medical) - derived from / extending ACE Anvil
// Copyright (C) 2024 acemod
// Copyright (C) 2026 82nd Medical mod authors
// Modified by the 82nd Medical mod authors, 2026: Modifies ACE_Medical_IVitalState to incorporate MED82 vasopressor/blood effects into Mean Arterial Pressure.
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

modded class ACE_Medical_IVitalState : ACE_FSM_StateBase<ACE_Medical_CharacterContext>
{
	override protected float ComputeMeanArterialPressure(ACE_Medical_CharacterContext context, float timeSlice)
	{
		float meanAP = super.ComputeMeanArterialPressure(context, timeSlice);
		if (context && context.m_pVitals && meanAP > 0.0)
			meanAP *= context.m_pVitals.MED82_GetVasoactiveMAPMultiplier();

		return meanAP;
	}
}
