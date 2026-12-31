// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU GPL v2 or later; see LICENSE.
// ABSOLUTELY NO WARRANTY; see LICENSE for details.

sealed class MED82_AttachAEDPadsUserAction : ScriptedUserAction
{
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
		if (!cardiacComp || cardiacComp.AreAEDPadsAttached() || cardiacComp.IsAEDDeployedOnly())
			return false;

		return MED82_AEDComponent.HasAEDInInventory(userChar);
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (!Replication.IsServer())
			return;

		RplId patientId = Replication.FindItemId(pOwnerEntity);
		MED82_AEDComponent aedComp = MED82_AEDComponent.FindAvailableAEDInInventory(pUserEntity, patientId);
		if (!aedComp)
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

		SCR_CharacterControllerComponent patientCtrl = SCR_CharacterControllerComponent.Cast(patient.GetCharacterController());
		if (patientCtrl && patientCtrl.GetLifeState() == ECharacterLifeState.DEAD)
			return;

		MED82_MonitorSyncComponent syncComp = MED82_MonitorSyncComponent.GetInstanceForMedic(pUserEntity);
		if (syncComp)
		{
			syncComp.StartAEDAttachPadsFromWorldAction(patient, pUserEntity);
			return;
		}

		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(pOwnerEntity.FindComponent(MED82_CardiacComponent));
		if (!cardiacComp || cardiacComp.AreAEDPadsAttached() || cardiacComp.IsAEDDeployedOnly() || !cardiacComp.SetAEDPadsAttached(true))
			return;

		aedComp.BindToPatient(patientId);
		cardiacComp.SetBoundAED(aedComp);

		int medicPlayerId = 0;
		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (playerMgr)
			medicPlayerId = playerMgr.GetPlayerIdFromControlledEntity(pUserEntity);
		if (medicPlayerId > 0)
			SCR_NotificationsComponent.SendToPlayer(medicPlayerId, ENotification.MED82_AED_PADS_ATTACHED);

		ACE_Medical_MedicationComponent medComp = ACE_Medical_MedicationComponent.Cast(pOwnerEntity.FindComponent(ACE_Medical_MedicationComponent));
		if (medComp)
			medComp.AddLogEntry("#MED82-Log_AEDPadsAttached", medicPlayerId);
	}

	override bool CanBePerformedScript(IEntity user)
	{
		if (!super.CanBePerformedScript(user))
			return false;

		if (!user || user == GetOwner())
			return false;

		SCR_ChimeraCharacter userChar = SCR_ChimeraCharacter.Cast(user);
		if (!userChar || userChar.IsInVehicle())
			return false;

		CharacterControllerComponent userController = userChar.GetCharacterController();
		if (!userController || userController.GetLifeState() != ECharacterLifeState.ALIVE)
			return false;

		SCR_ChimeraCharacter patient = SCR_ChimeraCharacter.Cast(GetOwner());
		if (!patient || patient.IsInVehicle())
			return false;

		SCR_CharacterControllerComponent patientCtrl = SCR_CharacterControllerComponent.Cast(patient.GetCharacterController());
		if (patientCtrl && patientCtrl.GetLifeState() == ECharacterLifeState.DEAD)
			return false;

		RplId patientId = Replication.FindItemId(patient);
		if (!MED82_AEDComponent.HasAvailableAEDInInventory(userChar, patientId))
		{
			SetCannotPerformReason("AED in use on another patient - remove pads first");
			return false;
		}

		return true;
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
