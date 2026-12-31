// 82nd Medical (MED82_Medical) - derived from / extending ACE Anvil
// Copyright (C) 2024 acemod
// Copyright (C) 2026 82nd Medical mod authors
// Modified by the 82nd Medical mod authors, 2026: Modifies ACE_Medical_ConsumableAmmoniumCarbonate to integrate MED82 cardiac/unconsciousness eligibility checks.
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

[BaseContainerProps()]
modded class ACE_Medical_ConsumableAmmoniumCarbonate : SCR_ConsumableEffectHealthItems
{
	override bool CanApplyEffect(notnull IEntity target, notnull IEntity user, out SCR_EConsumableFailReason failReason)
	{
		if (!MED82_Settings.m_bEnableAmmoniumCarbonate)
		{
			failReason = SCR_EConsumableFailReason.UNDAMAGED;
			return false;
		}

		return super.CanApplyEffect(target, user, failReason);
	}

	override bool CanApplyEffectToHZ(notnull IEntity target, notnull IEntity user, ECharacterHitZoneGroup group, out SCR_EConsumableFailReason failReason = SCR_EConsumableFailReason.NONE)
	{
		if (!MED82_Settings.m_bEnableAmmoniumCarbonate)
		{
			failReason = SCR_EConsumableFailReason.UNDAMAGED;
			return false;
		}

		return super.CanApplyEffectToHZ(target, user, group, failReason);
	}

	override void ApplyEffect(notnull IEntity target, notnull IEntity user, IEntity item, ItemUseParameters animParams)
	{
		if (item)
		{
			InventoryItemComponent lockComp = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
			if (lockComp)
				lockComp.RequestUserLock(user, false);
		}

		if (!MED82_Settings.m_bEnableAmmoniumCarbonate)
			return;

		super.ApplyEffect(target, user, item, animParams);
	}
}
