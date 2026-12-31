// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

[BaseContainerProps()]
sealed class MED82_ConsumableIOFAST1 : SCR_ConsumableEffectHealthItems
{
	override bool CanApplyEffect(notnull IEntity target, notnull IEntity user, out SCR_EConsumableFailReason failReason)
	{
		MED82_AccessComponent accessComp = MED82_AccessComponent.Cast(target.FindComponent(MED82_AccessComponent));
		if (!accessComp)
			return false;

		return accessComp.CanEstablishAccess(MED82_EAccessSite.STERNUM, MED82_EAccessType.IO_FAST1, failReason);
	}

	override bool CanApplyEffectToHZ(notnull IEntity target, notnull IEntity user, ECharacterHitZoneGroup group, out SCR_EConsumableFailReason failReason = SCR_EConsumableFailReason.NONE)
	{
		if (group != ECharacterHitZoneGroup.UPPERTORSO)
			return false;

		return CanApplyEffect(target, user, failReason);
	}

	override void ApplyEffect(notnull IEntity target, notnull IEntity user, IEntity item, ItemUseParameters animParams)
	{
		if (item)
		{
			InventoryItemComponent itemComp = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
			if (itemComp)
				itemComp.RequestUserLock(user, false);
		}

		if (!Replication.IsServer())
			return;

		MED82_AccessComponent accessComp = MED82_AccessComponent.Cast(target.FindComponent(MED82_AccessComponent));
		if (!accessComp)
			return;

		if (!accessComp.TryEstablishAccess(MED82_EAccessSite.STERNUM, MED82_EAccessType.IO_FAST1))
			return;

		int medicPlayerId = 0;
		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (playerMgr)
			medicPlayerId = playerMgr.GetPlayerIdFromControlledEntity(user);
		if (medicPlayerId > 0)
			SCR_NotificationsComponent.SendToPlayer(medicPlayerId, ENotification.MED82_IO_ESTABLISHED);

		ACE_Medical_MedicationComponent medicationComp = ACE_Medical_MedicationComponent.Cast(target.FindComponent(ACE_Medical_MedicationComponent));
		if (medicationComp)
			medicationComp.AddLogEntry("#MED82-Log_IOEstablished", medicPlayerId);
	}

	void MED82_ConsumableIOFAST1()
	{
		m_eConsumableType = SCR_EConsumableType.MED82_IO_FAST1;
	}
}
