// Copyright (C) 2024 acemod
// Modified by 82nd Medical mod authors, 2026
// Licensed under the GNU GPL v2 or later; see LICENSE.
// ABSOLUTELY NO WARRANTY; see LICENSE for details.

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
