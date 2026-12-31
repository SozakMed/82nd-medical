// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

[BaseContainerProps()]
sealed class MED82_ConsumableIV16G : SCR_ConsumableEffectHealthItems
{
	override bool CanApplyEffect(notnull IEntity target, notnull IEntity user, out SCR_EConsumableFailReason failReason)
	{
		MED82_AccessComponent accessComp = MED82_AccessComponent.Cast(target.FindComponent(MED82_AccessComponent));
		if (!accessComp)
			return false;

		if (accessComp.FindFirstAvailableIVSite(MED82_EAccessType.IV_16G) == MED82_EAccessSite.COUNT)
		{
			failReason = SCR_EConsumableFailReason.ALREADY_APPLIED;
			return false;
		}

		return true;
	}

	override bool CanApplyEffectToHZ(notnull IEntity target, notnull IEntity user, ECharacterHitZoneGroup group, out SCR_EConsumableFailReason failReason = SCR_EConsumableFailReason.NONE)
	{
		MED82_AccessComponent accessComp = MED82_AccessComponent.Cast(target.FindComponent(MED82_AccessComponent));
		if (!accessComp)
			return false;

		MED82_EAccessSite site = MED82_AccessComponent.HitZoneGroupToAccessSite(group);
		return accessComp.CanEstablishAccess(site, MED82_EAccessType.IV_16G, failReason);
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

		MED82_EAccessSite targetSite = MED82_EAccessSite.COUNT;
		ChimeraCharacter targetChar = ChimeraCharacter.Cast(target);
		if (targetChar && animParams)
		{
			SCR_CharacterDamageManagerComponent damageMgr = SCR_CharacterDamageManagerComponent.Cast(targetChar.GetDamageManager());
			if (damageMgr)
			{
				ECharacterHitZoneGroup hzGroup = damageMgr.FindAssociatedHitZoneGroup(animParams.GetIntParam());
				targetSite = MED82_AccessComponent.HitZoneGroupToAccessSite(hzGroup);
			}
		}

		if (!MED82_AccessComponent.IsLimbSite(targetSite))
			targetSite = accessComp.FindFirstAvailableIVSite(MED82_EAccessType.IV_16G);

		if (!accessComp.TryEstablishAccess(targetSite, MED82_EAccessType.IV_16G))
			return;

		int medicPlayerId = 0;
		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (playerMgr)
			medicPlayerId = playerMgr.GetPlayerIdFromControlledEntity(user);
		if (medicPlayerId > 0)
			SCR_NotificationsComponent.SendToPlayer(medicPlayerId, ENotification.MED82_IV_ESTABLISHED);

		ACE_Medical_MedicationComponent medicationComp = ACE_Medical_MedicationComponent.Cast(target.FindComponent(ACE_Medical_MedicationComponent));
		if (medicationComp)
			medicationComp.AddLogEntry("#MED82-Log_IVEstablished", medicPlayerId);
	}

	void MED82_ConsumableIV16G()
	{
		m_eConsumableType = SCR_EConsumableType.MED82_IV_16G;
	}
}
