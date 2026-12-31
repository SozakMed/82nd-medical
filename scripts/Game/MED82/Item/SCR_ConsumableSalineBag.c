// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU GPL v2 or later; see LICENSE.
// ABSOLUTELY NO WARRANTY; see LICENSE for details.

[BaseContainerProps()]
modded class SCR_ConsumableSalineBag : SCR_ConsumableEffectHealthItems
{
	protected static const float MED82_SALINE_VOLUME_ML = 500.0;

	override bool CanApplyEffect(notnull IEntity target, notnull IEntity user, out SCR_EConsumableFailReason failReason = SCR_EConsumableFailReason.NONE)
	{
		if (!super.CanApplyEffect(target, user, failReason))
			return false;

		if (!MED82_Settings.m_bRequireVascularAccessForSaline)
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
		if (!super.CanApplyEffectToHZ(target, user, group, failReason))
			return false;

		return CanApplyEffect(target, user, failReason);
	}

	override void ApplyEffect(notnull IEntity target, notnull IEntity user, IEntity item, ItemUseParameters animParams)
	{
		MED82_BloodComponent bloodComp = MED82_BloodComponent.Cast(target.FindComponent(MED82_BloodComponent));
		MED82_AccessComponent accessComp = MED82_AccessComponent.Cast(target.FindComponent(MED82_AccessComponent));

		if (MED82_Settings.m_bRequireVascularAccessForSaline && (!accessComp || !accessComp.HasAnyVascularAccess()))
		{
			if (item)
			{
				InventoryItemComponent itemComp = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
				if (itemComp)
					itemComp.RequestUserLock(user, false);
			}

			return;
		}

		if (bloodComp && (!accessComp || accessComp.HasAnyVascularAccess()))
		{
			if (item)
			{
				InventoryItemComponent itemComp = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
				if (itemComp)
					itemComp.RequestUserLock(user, false);
			}

			if (!Replication.IsServer())
				return;

			int medicPlayerId = 0;
			PlayerManager playerMgr = GetGame().GetPlayerManager();
			if (playerMgr)
				medicPlayerId = playerMgr.GetPlayerIdFromControlledEntity(user);
			if (bloodComp.QueueInfusion(MED82_EFluidType.SALINE, MED82_SALINE_VOLUME_ML))
			{
				if (medicPlayerId > 0)
					SCR_NotificationsComponent.SendToPlayer(medicPlayerId, ENotification.MED82_INFUSION_STARTED, Math.Round(MED82_SALINE_VOLUME_ML));

				ACE_Medical_MedicationComponent medicationComp = ACE_Medical_MedicationComponent.Cast(target.FindComponent(ACE_Medical_MedicationComponent));
				if (medicationComp && item)
				{
					InventoryItemComponent itemComp = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
					if (itemComp && itemComp.GetUIInfo())
						medicationComp.AddLogEntry(itemComp.GetUIInfo().GetName(), medicPlayerId);
				}

				if (item)
					bloodComp.WrapFluidBagOnArm(user, item);
			}

			return;
		}

		super.ApplyEffect(target, user, item, animParams);
	}
}
