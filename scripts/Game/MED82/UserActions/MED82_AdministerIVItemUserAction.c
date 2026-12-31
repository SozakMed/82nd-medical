// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

sealed class MED82_AdministerIVItemUserAction : SCR_HealingUserAction
{
	[Attribute("#MED82-FailReason_NoVascularAccess", UIWidgets.EditBox, "No access reason")]
	protected LocalizedString m_sNoVascularAccess;

	override bool CanBePerformedScript(IEntity user)
	{
		ChimeraCharacter userCharacter = ChimeraCharacter.Cast(user);
		if (!userCharacter)
			return false;

		SCR_ConsumableItemComponent consumableComponent = GetConsumableComponent(userCharacter);
		if (!consumableComponent)
			return false;

		SCR_ConsumableEffectHealthItems healthEffect = SCR_ConsumableEffectHealthItems.Cast(consumableComponent.GetConsumableEffect());
		if (!healthEffect)
			return false;

		SCR_EConsumableFailReason reason = SCR_EConsumableFailReason.NONE;
		if (!healthEffect.CanApplyEffectToHZ(GetOwner(), userCharacter, m_eHitZoneGroup, reason))
		{
			MED82_AccessComponent accessComp = null;
			IEntity owner = GetOwner();
			if (owner)
				accessComp = MED82_AccessComponent.Cast(owner.FindComponent(MED82_AccessComponent));
			if (!accessComp || !accessComp.HasAnyVascularAccess())
				SetCannotPerformReason(m_sNoVascularAccess);

			return false;
		}

		return true;
	}
}
