// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

sealed class MED82_DeliverShockUserAction : ScriptedUserAction
{
	[Attribute("#MED82-FailReason_AEDCharging", UIWidgets.EditBox, "AED charging reason")]
	protected LocalizedString m_sAEDCharging;

	override bool CanBeShownScript(IEntity user)
	{
		if (!super.CanBeShownScript(user))
			return false;

		if (!user || user == GetOwner())
			return false;

		SCR_ChimeraCharacter userChar = SCR_ChimeraCharacter.Cast(user);
		if (!userChar || userChar.IsInVehicle())
			return false;

		CharacterControllerComponent userController = userChar.GetCharacterController();
		if (!userController || userController.IsSwimming() || userController.IsFalling())
			return false;

		SCR_ChimeraCharacter ownerChar = SCR_ChimeraCharacter.Cast(GetOwner());
		if (!ownerChar || ownerChar.IsInVehicle())
			return false;

		CharacterControllerComponent ownerController = ownerChar.GetCharacterController();
		if (!ownerController || ownerController.GetLifeState() == ECharacterLifeState.DEAD)
			return false;

		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(ownerChar.FindComponent(MED82_CardiacComponent));
		if (!cardiacComp || !cardiacComp.AreAEDPadsAttached())
			return false;

		return MED82_AEDComponent.HasAEDInInventory(userChar);
	}

	override bool CanBePerformedScript(IEntity user)
	{
		if (!user || user == GetOwner())
			return false;

		SCR_ChimeraCharacter userChar = SCR_ChimeraCharacter.Cast(user);
		if (!userChar || userChar.IsInVehicle())
			return false;

		CharacterControllerComponent userController = userChar.GetCharacterController();
		if (!userController || userController.GetLifeState() != ECharacterLifeState.ALIVE)
			return false;

		IEntity owner = GetOwner();
		if (!owner)
			return false;

		SCR_ChimeraCharacter patient = SCR_ChimeraCharacter.Cast(owner);
		if (!patient || patient.IsInVehicle())
			return false;

		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(owner.FindComponent(MED82_CardiacComponent));
		if (!cardiacComp)
			return false;

		if (!cardiacComp.IsShockOffCooldown() || cardiacComp.IsAEDCharging())
		{
			SetCannotPerformReason(m_sAEDCharging);
			return false;
		}

		return true;
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (!Replication.IsServer())
			return;

		if (!pUserEntity || !pOwnerEntity || pUserEntity == pOwnerEntity)
			return;

		SCR_ChimeraCharacter userChar = SCR_ChimeraCharacter.Cast(pUserEntity);
		if (!userChar || userChar.IsInVehicle())
			return;

		CharacterControllerComponent userController = userChar.GetCharacterController();
		if (!userController || userController.GetLifeState() != ECharacterLifeState.ALIVE)
			return;

		SCR_ChimeraCharacter patient = SCR_ChimeraCharacter.Cast(pOwnerEntity);
		if (!patient || patient.IsInVehicle())
			return;

		if (!MED82_AEDComponent.HasAEDInInventory(pUserEntity))
			return;

		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(pOwnerEntity.FindComponent(MED82_CardiacComponent));
		if (!cardiacComp)
			return;

		int medicPlayerId = 0;
		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (playerMgr)
			medicPlayerId = playerMgr.GetPlayerIdFromControlledEntity(pUserEntity);
		if (!cardiacComp.IsAEDCharged())
		{
			cardiacComp.StartAEDCharging();
			return;
		}

		MED82_EShockResult result = cardiacComp.TryDeliverShock(pUserEntity);

		ENotification notif = ENotification.MED82_AED_NO_SHOCK_ADVISED;
		string logKey = "";

		switch (result)
		{
			case MED82_EShockResult.ROSC:
				notif = ENotification.MED82_AED_SHOCK_ROSC;
				logKey = "#MED82-Log_AEDShockROSC";
				break;
			case MED82_EShockResult.SHOCK_NO_ROSC:
				notif = ENotification.MED82_AED_SHOCK_NO_ROSC;
				logKey = "#MED82-Log_AEDShockDelivered";
				break;
			case MED82_EShockResult.NO_SHOCK_ADVISED:
				notif = ENotification.MED82_AED_NO_SHOCK_ADVISED;
				break;
			case MED82_EShockResult.INDUCED_VF:
				notif = ENotification.MED82_AED_SHOCK_INDUCED_VF;
				logKey = "#MED82-Log_AEDShockDelivered";
				break;
			case MED82_EShockResult.ON_COOLDOWN:
				notif = ENotification.MED82_AED_ON_COOLDOWN;
				break;
			default:
				return;
		}

		if (medicPlayerId > 0)
			SCR_NotificationsComponent.SendToPlayer(medicPlayerId, notif);

		if (logKey != "")
		{
			ACE_Medical_MedicationComponent medComp = ACE_Medical_MedicationComponent.Cast(pOwnerEntity.FindComponent(ACE_Medical_MedicationComponent));
			if (medComp)
				medComp.AddLogEntry(logKey, medicPlayerId);
		}
	}

	override bool HasLocalEffectOnlyScript()
	{
		return false;
	}

	override bool CanBroadcastScript()
	{
		return false;
	}
}
