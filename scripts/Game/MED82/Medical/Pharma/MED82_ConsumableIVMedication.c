// Copyright (C) 2024 acemod
// Modified by 82nd Medical mod authors, 2026
// Licensed under the GNU GPL v2 or later; see LICENSE.
// ABSOLUTELY NO WARRANTY; see LICENSE for details.

[BaseContainerProps()]
sealed class MED82_ConsumableIVMedication : ACE_Medical_ConsumableMedication
{
	[Attribute(defvalue: "true", desc: "Requires IV or IO access")]
	protected bool m_bRequireVascularAccess;

	override bool CanApplyEffect(notnull IEntity target, notnull IEntity user, out SCR_EConsumableFailReason failReason = SCR_EConsumableFailReason.NONE)
	{
		if (!super.CanApplyEffect(target, user, failReason))
			return false;

		if (!m_bRequireVascularAccess)
			return true;

		MED82_AccessComponent accessComp = MED82_AccessComponent.Cast(target.FindComponent(MED82_AccessComponent));
		if (!accessComp || !accessComp.HasAnyVascularAccess())
		{
			failReason = SCR_EConsumableFailReason.UNDAMAGED;
			return false;
		}

		return true;
	}

	override bool CanApplyEffectToHZ(notnull IEntity target, notnull IEntity user, ECharacterHitZoneGroup group, out SCR_EConsumableFailReason failReason = SCR_EConsumableFailReason.NONE)
	{
		return CanApplyEffect(target, user, failReason);
	}
}
