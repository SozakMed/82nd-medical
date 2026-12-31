// Copyright (C) 2024 acemod
// Modified by 82nd Medical mod authors, 2026
// Licensed under the GNU GPL v2 or later; see LICENSE.
// ABSOLUTELY NO WARRANTY; see LICENSE for details.

modded class ACE_Medical_ReviveTransition : ACE_FSM_ITransition<ACE_Medical_CharacterContext>
{
	override bool ShouldBePerformed(ACE_Medical_CharacterContext context, float timeSlice)
	{
		if (!context || !context.m_pObject || !context.m_pVitals)
			return super.ShouldBePerformed(context, timeSlice);

		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(context.m_pObject.FindComponent(MED82_CardiacComponent));
		if (!cardiacComp)
			return super.ShouldBePerformed(context, timeSlice);

		if (!s_pCirculationSettings)
			s_pCirculationSettings = ACE_SettingsHelperT<ACE_Medical_Circulation_Settings>.GetModSettings();

		if (!s_pCirculationSettings)
			return false;

		if (context.m_pVitals.GetMeanArterialPressure() > s_pCirculationSettings.m_CardiacArrestThresholds.m_fMeanArterialPressureHighKPA)
			return false;

		cardiacComp.EnsureArrestRhythmDetermined();

		context.m_fCPRSuccessCheckTimerS += timeSlice * context.m_pVitals.GetReviveSuccessCheckTimerScale();
		if (context.m_fCPRSuccessCheckTimerS < s_pCirculationSettings.m_fCPRSuccessCheckTimeoutS)
			return false;

		context.m_fCPRSuccessCheckTimerS = 0;

		if (ComputeReviveChance(context) <= 0.0)
			return false;

		return cardiacComp.OnCPRRoundCompleted(context);
	}

	override void OnPerform(ACE_Medical_CharacterContext context)
	{
		super.OnPerform(context);

		if (!context || !context.m_pObject)
			return;

		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(context.m_pObject.FindComponent(MED82_CardiacComponent));
		if (cardiacComp)
			cardiacComp.OnCPRAchievedROSC(context);
	}
}
