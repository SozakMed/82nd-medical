// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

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
