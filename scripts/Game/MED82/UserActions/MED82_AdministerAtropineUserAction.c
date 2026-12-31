// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU GPL v2 or later; see LICENSE.
// ABSOLUTELY NO WARRANTY; see LICENSE for details.

sealed class MED82_AdministerAtropineUserAction : SCR_HealingUserAction
{
	[Attribute("#MED82-FailReason_NotIndicated", UIWidgets.EditBox, "Not indicated reason")]
	protected LocalizedString m_sNotIndicated;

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
			SetCannotPerformReason(m_sNotIndicated);
			return false;
		}

		return true;
	}
}
