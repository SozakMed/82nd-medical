// 82nd Medical (MED82_Medical) - derived from / extending ACE Anvil
// Copyright (C) 2024 acemod
// Copyright (C) 2026 82nd Medical mod authors
// Modified by the 82nd Medical mod authors, 2026: Modifies ACE_Medical_BloodLossDamageEffect to apply MED82 TXA clotting reduction to effective blood loss.
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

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
