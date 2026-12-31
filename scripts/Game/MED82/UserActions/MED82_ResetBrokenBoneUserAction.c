// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

sealed class MED82_ResetBrokenBoneUserAction : ScriptedUserAction
{
	[Attribute("0", UIWidgets.ComboBox, "Limb hitzone group", "", ParamEnumArray.FromEnum(ECharacterHitZoneGroup))]
	protected ECharacterHitZoneGroup m_eHitZoneGroup;

	override bool CanBeShownScript(IEntity user)
	{
		if (!super.CanBeShownScript(user))
			return false;

		SCR_ChimeraCharacter userChar = SCR_ChimeraCharacter.Cast(user);
		if (!userChar || userChar.IsInVehicle())
			return false;

		CharacterControllerComponent userController = userChar.GetCharacterController();
		if (!userController || userController.IsSwimming() || userController.IsFalling())
			return false;

		IEntity owner = GetOwner();
		if (!owner)
			return false;

		SCR_ChimeraCharacter ownerChar = SCR_ChimeraCharacter.Cast(owner);
		if (ownerChar)
		{
			SCR_CharacterControllerComponent patientCtrl = SCR_CharacterControllerComponent.Cast(ownerChar.GetCharacterController());
			if (patientCtrl && patientCtrl.GetLifeState() == ECharacterLifeState.DEAD)
				return false;
		}

		MED82_SurgeryComponent surgeryComp = MED82_SurgeryComponent.Cast(owner.FindComponent(MED82_SurgeryComponent));
		if (!surgeryComp)
			return false;

		return surgeryComp.HasBrokenBoneOnLimb(m_eHitZoneGroup);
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

		SCR_CharacterControllerComponent patientCtrl = SCR_CharacterControllerComponent.Cast(patient.GetCharacterController());
		if (patientCtrl && patientCtrl.GetLifeState() == ECharacterLifeState.DEAD)
			return;

		MED82_MonitorSyncComponent syncComp = MED82_MonitorSyncComponent.GetInstanceForMedic(pUserEntity);
		if (syncComp)
		{
			syncComp.StartResetBoneFromWorldAction(patient, pUserEntity, m_eHitZoneGroup);
			return;
		}

		MED82_SurgeryComponent surgeryComp = MED82_SurgeryComponent.Cast(pOwnerEntity.FindComponent(MED82_SurgeryComponent));
		if (!surgeryComp)
			return;

		if (!surgeryComp.TryResetBrokenBone(m_eHitZoneGroup))
			return;

		int medicPlayerId = 0;
		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (playerMgr)
			medicPlayerId = playerMgr.GetPlayerIdFromControlledEntity(pUserEntity);
		if (medicPlayerId > 0)
			SCR_NotificationsComponent.SendToPlayer(medicPlayerId, ENotification.MED82_BONE_RESET);

		ACE_Medical_MedicationComponent medicationComp = ACE_Medical_MedicationComponent.Cast(pOwnerEntity.FindComponent(ACE_Medical_MedicationComponent));
		if (medicationComp)
			medicationComp.AddLogEntry("#MED82-Log_BoneReset", medicPlayerId);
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
