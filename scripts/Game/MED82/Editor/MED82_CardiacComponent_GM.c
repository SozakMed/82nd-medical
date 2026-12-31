// Copyright (C) 2024 acemod
// Modified by 82nd Medical mod authors, 2026
// Licensed under the GNU GPL v2 or later; see LICENSE.
// ABSOLUTELY NO WARRANTY; see LICENSE for details.

modded class ACE_Medical_CardiacArrestState : ACE_Medical_IVitalState
{

	override void OnEnter(ACE_Medical_CharacterContext context)
	{
		bool allowAIArrestForGM = false;
		MED82_CardiacComponent cardiacComp;

		if (context && context.m_pObject)
		{
			cardiacComp = MED82_CardiacComponent.Cast(context.m_pObject.FindComponent(MED82_CardiacComponent));
			if (cardiacComp && cardiacComp.MED82_IsGMInducedArrest() && s_pCirculationSettings && !s_pCirculationSettings.m_bCardiacArrestForAIEnabled && !ACE_EntityUtils.IsPlayer(context.m_pObject))
				allowAIArrestForGM = true;
		}

		if (!allowAIArrestForGM)
		{
			super.OnEnter(context);
			return;
		}

		s_pCirculationSettings.m_bCardiacArrestForAIEnabled = true;
		super.OnEnter(context);
		s_pCirculationSettings.m_bCardiacArrestForAIEnabled = false;
	}

	override void OnExit(ACE_Medical_CharacterContext context)
	{
		super.OnExit(context);

		if (!context || !context.m_pObject || !context.m_pVitals)
			return;

		ACE_Medical_EVitalStateID stateID = context.m_pVitals.GetVitalStateID();
		if (stateID == ACE_Medical_EVitalStateID.CARDIAC_ARREST || stateID == ACE_Medical_EVitalStateID.RESUSCITATION)
			return;

		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(context.m_pObject.FindComponent(MED82_CardiacComponent));
		if (cardiacComp)
			cardiacComp.MED82_ClearGMInducedArrest();
	}
}
