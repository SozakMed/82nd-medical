// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

[BaseContainerProps()]
sealed class MED82_ConsumableAtropineAutoinjector : SCR_ConsumableEffectHealthItems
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

		ACE_Medical_VitalsComponent vitals = ACE_Medical_VitalsComponent.Cast(target.FindComponent(ACE_Medical_VitalsComponent));
		if (vitals)
			vitals.MED82_ClearBradycardia();

		int medicPlayerId = 0;
		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (playerMgr)
			medicPlayerId = playerMgr.GetPlayerIdFromControlledEntity(user);
		if (medicPlayerId > 0)
			SCR_NotificationsComponent.SendToPlayer(medicPlayerId, ENotification.MED82_ATROPINE_ADMINISTERED);

		ACE_Medical_MedicationComponent medicationComp = ACE_Medical_MedicationComponent.Cast(target.FindComponent(ACE_Medical_MedicationComponent));
		if (medicationComp)
			medicationComp.AddLogEntry("#MED82-Log_AtropineAdministered", medicPlayerId);
	}

	void MED82_ConsumableAtropineAutoinjector()
	{
		m_eConsumableType = SCR_EConsumableType.MED82_ATROPINE_AUTOINJECTOR;
	}
}
