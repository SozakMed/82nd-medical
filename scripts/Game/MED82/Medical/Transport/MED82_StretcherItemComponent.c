// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

[ComponentEditorProps(category: "GameScripted/MED82/Transport", description: "Folded stretcher item")]
sealed class MED82_StretcherItemComponentClass : ScriptComponentClass
{
}

sealed class MED82_StretcherItemComponent : ScriptComponent
{
	[Attribute("{6E90E930D0AC1132}Prefabs/Props/Medical/MED82_DeployedStretcher.et", UIWidgets.ResourceNamePicker, "Deployed stretcher prefab", "et", category: "Stretcher")]
	protected ResourceName m_sDeployedStretcherPrefab;

	[Attribute(defvalue: "1.35", desc: "Deploy distance (m)", params: "0.5 3.0 0.05", category: "Stretcher")]
	protected float m_fDeployForwardDistanceM;

	protected bool m_bDeployed;

	bool CanDeploy(IEntity user, out string cannotPerformReason)
	{
		cannotPerformReason = string.Empty;

		SCR_ChimeraCharacter userChar = SCR_ChimeraCharacter.Cast(user);
		if (!userChar)
			return false;

		if (userChar.IsInVehicle())
		{
			cannotPerformReason = "#MED82-FailReason_InVehicle";
			return false;
		}

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(userChar.GetCharacterController());
		if (!controller || controller.GetLifeState() != ECharacterLifeState.ALIVE)
			return false;

		if (controller.IsSwimming() || controller.IsFalling())
		{
			cannotPerformReason = "#AR-UserActionUnavailable";
			return false;
		}

		if (controller.ACE_IsCarrier() || controller.ACE_IsCarried())
		{
			cannotPerformReason = "#ACE-UserAction_Carrying";
			return false;
		}

		if (m_sDeployedStretcherPrefab.IsEmpty())
			return false;

		return true;
	}

	bool DeployStretcher(notnull IEntity user)
	{
		if (!GetGame())
			return false;

		BaseWorld world = GetGame().GetWorld();
		if (!world || world.IsEditMode())
			return false;

		if (!Replication.IsServer() || m_bDeployed)
			return false;

		IEntity owner = GetOwner();
		if (!owner || owner.IsDeleted())
			return false;

		RplComponent rpl = RplComponent.Cast(owner.FindComponent(RplComponent));
		if (rpl && rpl.IsProxy())
			return false;

		string reason;
		if (!CanDeploy(user, reason))
			return false;

		Resource prefabRes = Resource.Load(m_sDeployedStretcherPrefab);
		if (!prefabRes || !prefabRes.IsValid())
			return false;

		EntitySpawnParams spawnParams = new EntitySpawnParams();
		spawnParams.TransformMode = ETransformMode.WORLD;
		MED82_StretcherQueryHelper.FindGroundedTransformInFront(user, m_fDeployForwardDistanceM, spawnParams.Transform);

		m_bDeployed = true;
		IEntity deployed = GetGame().SpawnEntityPrefab(prefabRes, owner.GetWorld(), spawnParams);
		if (!deployed)
			return false;

		int playerId = 0;
		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (playerMgr)
			playerId = playerMgr.GetPlayerIdFromControlledEntity(user);
		if (playerId > 0)
			SCR_NotificationsComponent.SendToPlayer(playerId, ENotification.MED82_STRETCHER_DEPLOYED);

		SCR_ConsumableItemComponent consumableComp = SCR_ConsumableItemComponent.Cast(owner.FindComponent(SCR_ConsumableItemComponent));
		if (consumableComp)
			consumableComp.ModeClear(EGadgetMode.IN_HAND);

		InventoryItemComponent itemComp = InventoryItemComponent.Cast(owner.FindComponent(InventoryItemComponent));
		if (itemComp)
			itemComp.RequestUserLock(user, false);

		SCR_InventoryStorageManagerComponent invManager = SCR_InventoryStorageManagerComponent.Cast(user.FindComponent(SCR_InventoryStorageManagerComponent));
		bool deletedFromInv = false;
		if (invManager)
			deletedFromInv = invManager.TryDeleteItem(owner, null);

		if (!deletedFromInv && !owner.IsDeleted())
			RplComponent.DeleteRplEntity(owner, false);

		return true;
	}
}
