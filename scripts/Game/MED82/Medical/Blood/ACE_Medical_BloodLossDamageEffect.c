// Copyright (C) 2024 acemod
// Modified by 82nd Medical mod authors, 2026
// Licensed under the GNU GPL v2 or later; see LICENSE.
// ABSOLUTELY NO WARRANTY; see LICENSE for details.

modded class ACE_Medical_BloodLossDamageEffect : SCR_DotDamageEffect
{
	protected MED82_BloodComponent m_pBloodComponent;

	override bool HijackDamageEffect(SCR_ExtendedDamageManagerComponent dmgManager)
	{
		if (super.HijackDamageEffect(dmgManager))
			return true;

		IEntity owner = dmgManager.GetOwner();
		if (owner)
			m_pBloodComponent = MED82_BloodComponent.Cast(owner.FindComponent(MED82_BloodComponent));

		return false;
	}

	override protected float ComputeEffectiveTotalBloodLoss(float timeSlice, SCR_ExtendedDamageManagerComponent dmgManager)
	{
		float totalBloodLoss = super.ComputeEffectiveTotalBloodLoss(timeSlice, dmgManager);
		if (m_pBloodComponent)
			totalBloodLoss *= m_pBloodComponent.GetBleedingRateMultiplier();

		return totalBloodLoss;
	}
}
