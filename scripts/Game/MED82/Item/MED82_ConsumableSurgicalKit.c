// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

[BaseContainerProps()]
sealed class MED82_ConsumableSurgicalKit : SCR_ConsumableEffectHealthItems
{
	override bool CanApplyEffect(notnull IEntity target, notnull IEntity user, out SCR_EConsumableFailReason failReason)
	{
		MED82_SurgeryComponent surgeryComp = MED82_SurgeryComponent.Cast(target.FindComponent(MED82_SurgeryComponent));
		if (!surgeryComp || !surgeryComp.HasSevereInjury())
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

		MED82_SurgeryComponent surgeryComp = MED82_SurgeryComponent.Cast(target.FindComponent(MED82_SurgeryComponent));
		if (!surgeryComp)
			return;

		bool passedOutFromPain = false;
		if (!surgeryComp.TrySutureSevereInjury(passedOutFromPain))
			return;

		int medicPlayerId = 0;
		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (playerMgr)
			medicPlayerId = playerMgr.GetPlayerIdFromControlledEntity(user);
		ACE_Medical_MedicationComponent medicationComp = ACE_Medical_MedicationComponent.Cast(target.FindComponent(ACE_Medical_MedicationComponent));

		if (passedOutFromPain)
		{
			if (medicPlayerId > 0)
				SCR_NotificationsComponent.SendToPlayer(medicPlayerId, ENotification.MED82_SUTURE_NO_LIDOCAINE_PASSOUT);

			if (medicationComp)
				medicationComp.AddLogEntry("#MED82-Log_SevereInjurySuturedNoLidocaine", medicPlayerId);
		}
		else
		{
			if (medicPlayerId > 0)
				SCR_NotificationsComponent.SendToPlayer(medicPlayerId, ENotification.MED82_SUTURE_SUCCESS);

			if (medicationComp)
				medicationComp.AddLogEntry("#MED82-Log_SevereInjurySutured", medicPlayerId);
		}
	}

	void MED82_ConsumableSurgicalKit()
	{
		m_eConsumableType = SCR_EConsumableType.MED82_SURGICAL_KIT;
	}
}
