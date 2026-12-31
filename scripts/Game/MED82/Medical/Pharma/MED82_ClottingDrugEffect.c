// 82nd Medical (MED82_Medical) - derived from / extending ACE Anvil
// Copyright (C) 2024 acemod
// Copyright (C) 2026 82nd Medical mod authors
// Modified by the 82nd Medical mod authors, 2026: Extends ACE_Medical_HillDrugEffectConfig to implement MED82 antifibrinolytic clotting effect for TXA.
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

sealed class MED82_ClottingDrugEffect : ACE_Medical_HillDrugEffectConfig
{
	void MED82_ClottingDrugEffect()
	{
		if (m_fMaxEffect <= 0.0)
			m_fMaxEffect = 0.55;
	}

	void SetMaxEffect(float maxEffect)
	{
		m_fMaxEffect = maxEffect;
	}

	override void ApplyEffect(ACE_Medical_CharacterContext targetContext, map<ACE_Medical_EDrugType, float> concentrations)
	{
		if (!targetContext || !targetContext.m_pObject)
			return;

		m_fMaxEffect = MED82_Settings.m_fTXAMaxClottingBoost;

		MED82_BloodComponent bloodComp = MED82_BloodComponent.Cast(targetContext.m_pObject.FindComponent(MED82_BloodComponent));
		if (bloodComp)
			bloodComp.SetTXAClottingBoost(ComputeEffect(concentrations));
	}

	override void ClearEffect(ACE_Medical_CharacterContext targetContext)
	{
		if (!targetContext || !targetContext.m_pObject)
			return;

		MED82_BloodComponent bloodComp = MED82_BloodComponent.Cast(targetContext.m_pObject.FindComponent(MED82_BloodComponent));
		if (bloodComp)
			bloodComp.SetTXAClottingBoost(0.0);
	}

#ifdef ENABLE_DIAG
	override void OnDiag(ACE_Medical_CharacterContext targetContext, float timeSlice)
	{
		if (!targetContext || !targetContext.m_pObject)
			return;

		MED82_BloodComponent bloodComp = MED82_BloodComponent.Cast(targetContext.m_pObject.FindComponent(MED82_BloodComponent));
		if (bloodComp)
			DbgUI.Text(string.Format("- TXA clotting boost:      %1 %%", bloodComp.GetClottingFactor() * 100.0));
	}
#endif
}
