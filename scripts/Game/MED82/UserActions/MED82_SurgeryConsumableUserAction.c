// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

sealed class MED82_SurgeryConsumableUserAction : SCR_HealingUserAction
{
	[Attribute("#MED82-FailReason_NotIndicated", UIWidgets.EditBox, "No severe injury reason")]
	protected LocalizedString m_sNotIndicated;

	override bool CanBeShownScript(IEntity user)
	{
		if (!super.CanBeShownScript(user))
			return false;

		IEntity owner = GetOwner();
		if (!owner)
			return false;

		MED82_SurgeryComponent surgeryComp = MED82_SurgeryComponent.Cast(owner.FindComponent(MED82_SurgeryComponent));
		return surgeryComp && surgeryComp.HasSevereInjury();
	}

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

		IEntity owner = GetOwner();
		if (!owner)
			return false;

		SCR_EConsumableFailReason reason = SCR_EConsumableFailReason.NONE;
		if (!healthEffect.CanApplyEffectToHZ(owner, userCharacter, m_eHitZoneGroup, reason))
		{
			SetCannotPerformReason(m_sNotIndicated);
			return false;
		}

		return true;
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (Replication.IsServer() && pOwnerEntity && pUserEntity && pOwnerEntity != pUserEntity)
		{
			SCR_ChimeraCharacter patientChar = SCR_ChimeraCharacter.Cast(pOwnerEntity);
			PlayerManager playerMgr = GetGame().GetPlayerManager();
			if (patientChar && playerMgr)
			{
				int medicPlayerId = playerMgr.GetPlayerIdFromControlledEntity(pUserEntity);
				PlayerController medicPC = playerMgr.GetPlayerController(medicPlayerId);
				if (medicPC)
				{
					MED82_MonitorSyncComponent syncComp = MED82_MonitorSyncComponent.Cast(medicPC.FindComponent(MED82_MonitorSyncComponent));
					if (syncComp && syncComp.StartSurgicalKitFromWorldAction(patientChar, pUserEntity))
						return;
				}
			}
		}

		super.PerformAction(pOwnerEntity, pUserEntity);
	}
}
