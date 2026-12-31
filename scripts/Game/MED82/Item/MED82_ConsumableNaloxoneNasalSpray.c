// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

[BaseContainerProps()]
sealed class MED82_ConsumableNaloxoneNasalSpray : SCR_ConsumableEffectHealthItems
{
	override bool CanApplyEffect(notnull IEntity target, notnull IEntity user, out SCR_EConsumableFailReason failReason = SCR_EConsumableFailReason.NONE)
	{
		SCR_ChimeraCharacter targetChar = SCR_ChimeraCharacter.Cast(target);
		if (!targetChar)
			return false;

		CharacterControllerComponent ctrl = targetChar.GetCharacterController();
		if (!ctrl || ctrl.GetLifeState() == ECharacterLifeState.DEAD)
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

		int medicPlayerId = 0;
		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (playerMgr)
			medicPlayerId = playerMgr.GetPlayerIdFromControlledEntity(user);
		ACE_Medical_MedicationComponent medicationComp = ACE_Medical_MedicationComponent.Cast(target.FindComponent(ACE_Medical_MedicationComponent));
		if (medicationComp)
		{
			medicationComp.MED82_RemoveOneOpioidDose();
			medicationComp.AddLogEntry("#MED82-Log_NaloxoneAdministered", medicPlayerId);
		}

		if (medicPlayerId > 0)
			SCR_NotificationsComponent.SendToPlayer(medicPlayerId, ENotification.MED82_NALOXONE_ADMINISTERED);
	}

	void MED82_ConsumableNaloxoneNasalSpray()
	{
		m_eConsumableType = SCR_EConsumableType.MED82_NALOXONE_NASAL_SPRAY;
	}
}
