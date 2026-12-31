// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

[ComponentEditorProps(category: "GameScripted/MED82/Transport", description: "Deployable stretcher")]
sealed class MED82_StretcherComponentClass : ScriptComponentClass
{
}

sealed class MED82_StretcherComponent : ScriptComponent
{
	[Attribute("{6E906BF4717952AE}Prefabs/Items/Medicine/MED82_FoldedStretcher.et", UIWidgets.ResourceNamePicker, "Folded stretcher prefab", "et", category: "Stretcher")]
	protected ResourceName m_sFoldedStretcherPrefab;

	[Attribute("0 0.22 0", UIWidgets.Coords, "Patient offset", category: "Stretcher")]
	protected vector m_vPatientLocalOffset;

	[Attribute("0 0 0", UIWidgets.Coords, "Patient angles", category: "Stretcher")]
	protected vector m_vPatientLocalAngles;

	[Attribute("0 0.65 1.15", UIWidgets.Coords, "Carry offset", category: "Stretcher")]
	protected vector m_vCarryLocalOffset;

	[Attribute("0 0 0", UIWidgets.Coords, "Carry angles", category: "Stretcher")]
	protected vector m_vCarryLocalAngles;

	[Attribute(defvalue: "0.8", desc: "Carry speed limit", params: "0.2 1.0 0.05", category: "Stretcher")]
	protected float m_fCarrierSpeedLimit;

	[Attribute(defvalue: "2.8", desc: "Patient search radius (m)", params: "1.0 6.0 0.1", category: "Stretcher")]
	protected float m_fPatientSearchRadiusM;

	[Attribute(defvalue: "5.5", desc: "Vehicle search radius (m)", params: "2.0 10.0 0.25", category: "Stretcher")]
	protected float m_fVehicleSearchRadiusM;

	[Attribute(defvalue: "1.2", desc: "Place distance (m)", params: "0.5 2.5 0.05", category: "Stretcher")]
	protected float m_fPlaceForwardDistanceM;

	protected static const int LOAD_PLACE_POLL_DELAY_MS = 100;
	protected static const int LOAD_PLACE_MAX_POLL_ATTEMPTS = 5;
	protected static const int JIP_ATTACH_RETRY_MS = 250;
	protected static const int JIP_ATTACH_MAX_RETRIES = 12;

	[RplProp(onRplName: "OnStateReplicated")]
	protected int m_iState = MED82_EStretcherState.DEPLOYED_EMPTY;

	[RplProp(onRplName: "OnPatientReplicated")]
	protected RplId m_iPatientRplId = RplId.Invalid();

	[RplProp(onRplName: "OnCarrierReplicated")]
	protected RplId m_iCarrierRplId = RplId.Invalid();

	[RplProp(onRplName: "OnPlacedTransformReplicated")]
	protected vector m_vPlacedOrigin;

	[RplProp(onRplName: "OnPlacedTransformReplicated")]
	protected vector m_vPlacedAngles;

	[RplProp(onRplName: "OnPlacedTransformReplicated")]
	protected bool m_bHasPlacedTransform;

	protected SCR_ChimeraCharacter m_pPatient;
	protected SCR_ChimeraCharacter m_pCarrier;
	protected bool m_bCarrierOwnerHandlersAttached;
	protected bool m_bCarrierAuthorityHandlersAttached;
	protected bool m_bPatientAuthorityHandlersAttached;

	protected int m_iJIPAttachRetries;

	protected SCR_ChimeraCharacter m_pPendingLoadPatient;
	protected IEntity m_pPendingLoadVehicle;
	protected BaseCompartmentSlot m_pPendingLoadSlot;
	protected IEntity m_pPendingLoadActor;
	protected int m_iPendingLoadAttempts;
	protected ref array<int> m_aSavedStretcherGeomLayers;
	protected bool m_bFolded;

	protected bool IsEditModeSafe()
	{
		if (!GetGame())
			return true;

		BaseWorld world = GetGame().GetWorld();
		return !world || world.IsEditMode();
	}

	protected ScriptCallQueue GetSafeCallqueue()
	{
		if (!GetGame())
			return null;

		return GetGame().GetCallqueue();
	}

	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);

		if (IsEditModeSafe())
			return;
	}

	override void OnDelete(IEntity owner)
	{
		if (!IsEditModeSafe())
		{
			ScriptCallQueue callQueue = GetSafeCallqueue();
			if (callQueue)
			{
					callQueue.Remove(PollPendingLoadTransfer);
				callQueue.Remove(RetryPendingJIPAttachments);
			}
			DetachCarrierOwnerHandlers();
			DetachCarrierAuthorityHandlers();
			DetachPatientAuthorityHandlers();

			if (m_pPatient && owner && m_pPatient.GetParent() == owner && !IsPatientInStretcherCompartment(m_pPatient))
				owner.RemoveChild(m_pPatient, true);

			RestoreStretcherCollision(owner);
			if (m_pCarrier && owner && owner.GetParent() == m_pCarrier)
				m_pCarrier.RemoveChild(owner, true);
		}

		super.OnDelete(owner);
	}

	bool IsAuthority()
	{
		IEntity owner = GetOwner();
		if (!owner)
			return false;

		RplComponent rpl = RplComponent.Cast(owner.FindComponent(RplComponent));
		if (!rpl)
			return Replication.IsServer();

		return Replication.IsServer() && rpl.Role() == RplRole.Authority;
	}

	MED82_EStretcherState GetStretcherState()
	{
		return m_iState;
	}

	bool HasSecuredPatient()
	{
		return m_iPatientRplId.IsValid();
	}

	bool IsCarried()
	{
		return m_iCarrierRplId.IsValid();
	}


	protected RplId GetEntityRplId(IEntity ent)
	{
		if (!ent)
			return RplId.Invalid();

		RplComponent rpl = RplComponent.Cast(ent.FindComponent(RplComponent));
		if (!rpl)
			return RplId.Invalid();

		return rpl.Id();
	}

	protected SCR_ChimeraCharacter ResolveCharacterFromRplId(RplId id)
	{
		if (!id.IsValid())
			return null;

		RplComponent rpl = RplComponent.Cast(Replication.FindItem(id));
		if (!rpl)
			return null;

		return SCR_ChimeraCharacter.Cast(rpl.GetEntity());
	}

	protected BaseCompartmentSlot GetStretcherPatientSlot()
	{
		IEntity owner = GetOwner();
		if (!owner)
			return null;

		BaseCompartmentManagerComponent compMgr = BaseCompartmentManagerComponent.Cast(owner.FindComponent(BaseCompartmentManagerComponent));
		if (!compMgr)
			return null;

		array<BaseCompartmentSlot> slots = {};
		compMgr.GetCompartments(slots);
		foreach (BaseCompartmentSlot slot : slots)
		{
			if (slot && slot.GetType() == ECompartmentType.CARGO)
				return slot;
		}

		return null;
	}

	protected bool IsPatientInStretcherCompartment(SCR_ChimeraCharacter patient)
	{
		if (!patient)
			return false;

		BaseCompartmentSlot slot = GetStretcherPatientSlot();
		if (slot && slot.GetOccupant() == patient)
			return true;

		IEntity owner = GetOwner();
		return owner && patient.IsInVehicle() && patient.GetParent() == owner;
	}

	protected void EjectPatientFromStretcherCompartment(SCR_ChimeraCharacter patient, vector targetMat[4])
	{
		if (!patient)
			return;

		SCR_CompartmentAccessComponent compAccess = SCR_CompartmentAccessComponent.Cast(patient.GetCompartmentAccessComponent());
		if (!compAccess)
			return;

		compAccess.ACE_MoveOutVehicle(targetMat, false, true);

		RplComponent patientRpl = RplComponent.Cast(patient.FindComponent(RplComponent));
		if (patientRpl)
			patientRpl.ForceNodeMovement(targetMat[3]);
	}

	SCR_ChimeraCharacter GetSecuredPatient()
	{
		if (!m_pPatient && m_iPatientRplId.IsValid())
			m_pPatient = ResolveCharacterFromRplId(m_iPatientRplId);

		return m_pPatient;
	}

	SCR_ChimeraCharacter GetCarrier()
	{
		if (!m_pCarrier && m_iCarrierRplId.IsValid())
			m_pCarrier = ResolveCharacterFromRplId(m_iCarrierRplId);

		return m_pCarrier;
	}

	float GetPatientSearchRadiusM()
	{
		return m_fPatientSearchRadiusM;
	}

	float GetVehicleSearchRadiusM()
	{
		return m_fVehicleSearchRadiusM;
	}

	protected void UpdateStateFromOccupancy()
	{
		bool hasPatient = m_iPatientRplId.IsValid();
		bool isCarried = m_iCarrierRplId.IsValid();

		if (isCarried && hasPatient)
			m_iState = MED82_EStretcherState.CARRIED_OCCUPIED;
		else if (isCarried)
			m_iState = MED82_EStretcherState.CARRIED_EMPTY;
		else if (hasPatient)
			m_iState = MED82_EStretcherState.OCCUPIED;
		else
			m_iState = MED82_EStretcherState.DEPLOYED_EMPTY;
	}

	protected void NotifyActor(IEntity actor, ENotification notifType)
	{
		if (!actor)
			return;

		int playerId = 0;
		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (playerMgr)
			playerId = playerMgr.GetPlayerIdFromControlledEntity(actor);
		if (playerId > 0)
			SCR_NotificationsComponent.SendToPlayer(playerId, notifType);
	}

	bool CanSecurePatient(SCR_ChimeraCharacter patient, IEntity actor, out string cannotPerformReason)
	{
		cannotPerformReason = string.Empty;

		if (HasSecuredPatient())
		{
			cannotPerformReason = "#MED82-FailReason_StretcherOccupied";
			return false;
		}

		if (IsCarried())
		{
			cannotPerformReason = "#MED82-FailReason_StretcherCarried";
			return false;
		}

		if (!MED82_StretcherQueryHelper.IsCharacterEligiblePatient(patient, actor))
		{
			cannotPerformReason = "#MED82-FailReason_NoEligiblePatient";
			return false;
		}

		IEntity owner = GetOwner();
		if (!owner || vector.Distance(owner.GetOrigin(), patient.GetOrigin()) > m_fPatientSearchRadiusM + 0.5)
		{
			cannotPerformReason = "#MED82-FailReason_PatientTooFar";
			return false;
		}

		return true;
	}

	bool SecurePatient(notnull SCR_ChimeraCharacter patient, IEntity actor = null)
	{
		if (IsEditModeSafe() || !IsAuthority() || !Replication.IsServer())
			return false;

		string reason;
		if (!CanSecurePatient(patient, actor, reason))
			return false;

		BaseCompartmentSlot stretcherSlot = GetStretcherPatientSlot();
		if (!stretcherSlot || stretcherSlot.IsOccupied() || stretcherSlot.IsReserved())
			return false;

		SCR_CompartmentAccessComponent compAccess = SCR_CompartmentAccessComponent.Cast(patient.GetCompartmentAccessComponent());
		if (!compAccess || compAccess.ACE_IsGettingIn() || compAccess.ACE_IsGettingOut())
			return false;

		IEntity owner = GetOwner();
		if (!owner)
			return false;

		RplId patientId = GetEntityRplId(patient);
		if (!patientId.IsValid())
			return false;

		m_iPatientRplId = patientId;
		UpdateStateFromOccupancy();
		ApplyPatientAttachment(false);
		compAccess.ACE_GetInVehicle(owner, stretcherSlot, true);
		Replication.BumpMe();

		NotifyActor(actor, ENotification.MED82_PATIENT_SECURED);
		return true;
	}

	bool UnsecurePatient(IEntity actor = null, bool dropToGround = true)
	{
		if (IsEditModeSafe() || !IsAuthority() || !Replication.IsServer())
			return false;

		if (!HasSecuredPatient())
			return false;

		SCR_ChimeraCharacter releasedPatient = GetSecuredPatient();
		bool wasInStretcherSlot = IsPatientInStretcherCompartment(releasedPatient);
		if (!wasInStretcherSlot && releasedPatient)
		{
			SCR_CompartmentAccessComponent releasedAccess = SCR_CompartmentAccessComponent.Cast(releasedPatient.GetCompartmentAccessComponent());
			if (releasedAccess && releasedAccess.ACE_IsGettingIn())
				wasInStretcherSlot = true;
		}

		m_iPatientRplId = RplId.Invalid();
		UpdateStateFromOccupancy();
		ApplyPatientAttachment(false);
		Replication.BumpMe();

		if (releasedPatient && GetOwner())
		{
			vector groundMat[4];
			if (dropToGround)
				MED82_StretcherQueryHelper.FindGroundedTransformBeside(GetOwner(), 0.9, groundMat);
			else
			{
				GetOwner().GetTransform(groundMat);
				groundMat[3] = groundMat[3] + m_vPatientLocalOffset;
			}

			if (wasInStretcherSlot || IsPatientInStretcherCompartment(releasedPatient))
				EjectPatientFromStretcherCompartment(releasedPatient, groundMat);
			else if (dropToGround)
				releasedPatient.SetTransform(groundMat);
		}

		NotifyActor(actor, ENotification.MED82_PATIENT_UNSECURED);
		return true;
	}

	bool CanStartCarry(SCR_ChimeraCharacter carrier, out string cannotPerformReason)
	{
		cannotPerformReason = string.Empty;

		if (!carrier)
			return false;

		if (IsCarried())
		{
			cannotPerformReason = "#ACE-UserAction_Carrying";
			return false;
		}

		if (carrier.IsInVehicle())
		{
			cannotPerformReason = "#MED82-FailReason_InVehicle";
			return false;
		}

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(carrier.GetCharacterController());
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

		if (controller.GetStance() == ECharacterStance.PRONE)
		{
			cannotPerformReason = "#AR-Keybind_StanceProne";
			return false;
		}

		return true;
	}

	bool StartCarry(notnull SCR_ChimeraCharacter carrier)
	{
		if (IsEditModeSafe() || !IsAuthority() || !Replication.IsServer())
			return false;

		string reason;
		if (!CanStartCarry(carrier, reason))
			return false;

		RplId carrierId = GetEntityRplId(carrier);
		if (!carrierId.IsValid())
			return false;

		m_iCarrierRplId = carrierId;
		UpdateStateFromOccupancy();
		ApplyCarrierAttachment(false);
		Replication.BumpMe();

		return true;
	}

	bool PlaceStretcher(IEntity actor = null)
	{
		if (IsEditModeSafe() || !IsAuthority() || !Replication.IsServer())
			return false;

		if (!IsCarried())
			return false;

		SCR_ChimeraCharacter currentCarrier = GetCarrier();
		if (actor && currentCarrier && actor != currentCarrier)
			return false;

		SCR_ChimeraCharacter prevCarrier = currentCarrier;
		if (!prevCarrier)
			prevCarrier = SCR_ChimeraCharacter.Cast(actor);

		IEntity owner = GetOwner();
		if (owner && prevCarrier)
		{
			vector placeMat[4];
			MED82_StretcherQueryHelper.FindGroundedTransformInFront(prevCarrier, m_fPlaceForwardDistanceM, placeMat, owner, m_pPatient);
			m_vPlacedOrigin = placeMat[3];
			m_vPlacedAngles = Math3D.MatrixToAngles(placeMat);
			m_bHasPlacedTransform = true;
		}

		m_iCarrierRplId = RplId.Invalid();
		UpdateStateFromOccupancy();
		ApplyCarrierAttachment(false);
		Replication.BumpMe();

		return true;
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_PlaceStretcher()
	{
		if (!Replication.IsServer())
			return;

		PlaceStretcher(m_pCarrier);
	}

	bool LoadPatientIntoVehicle(notnull IEntity vehicle, notnull BaseCompartmentSlot slot, IEntity actor = null)
	{
		if (IsEditModeSafe() || !IsAuthority() || !Replication.IsServer())
			return false;

		if (!HasSecuredPatient())
			return false;

		if (slot.IsOccupied() || slot.IsReserved() || slot.GetType() != ECompartmentType.CARGO)
			return false;

		IEntity stretcherOwner = GetOwner();
		if (!stretcherOwner)
			return false;

		float maxVehicleDistM = m_fVehicleSearchRadiusM + 1.5;
		float vehicleDistM = vector.Distance(stretcherOwner.GetOrigin(), vehicle.GetOrigin());
		IEntity slotOwnerEntity = slot.GetOwner();
		if (slotOwnerEntity)
			vehicleDistM = Math.Min(vehicleDistM, vector.Distance(stretcherOwner.GetOrigin(), slotOwnerEntity.GetOrigin()));
		if (vehicleDistM > maxVehicleDistM)
			return false;

		SCR_ChimeraCharacter patient = GetSecuredPatient();
		if (!patient)
			return false;

		SCR_CompartmentAccessComponent compAccess = SCR_CompartmentAccessComponent.Cast(patient.GetCompartmentAccessComponent());
		if (!compAccess || compAccess.ACE_IsGettingIn() || compAccess.ACE_IsGettingOut())
			return false;

		IEntity slotOwner = slot.GetOwner();
		if (!slotOwner || !slotOwner.FindComponent(RplComponent) || !slotOwner.FindComponent(BaseCompartmentManagerComponent))
			slotOwner = vehicle;

		m_iPatientRplId = RplId.Invalid();
		UpdateStateFromOccupancy();
		ApplyPatientAttachment(false);
		Replication.BumpMe();

		compAccess.ACE_GetInVehicle(slotOwner, slot, true);
		NotifyActor(actor, ENotification.MED82_PATIENT_LOADED_VEHICLE);

		if (IsCarried())
		{
			m_pPendingLoadPatient = patient;
			m_pPendingLoadVehicle = vehicle;
			m_pPendingLoadSlot = slot;
			m_pPendingLoadActor = actor;
			m_iPendingLoadAttempts = 0;

			ScriptCallQueue callQueue = GetSafeCallqueue();
			if (callQueue)
			{
				callQueue.Remove(PollPendingLoadTransfer);
				callQueue.CallLater(PollPendingLoadTransfer, LOAD_PLACE_POLL_DELAY_MS, true);
			}
			else
			{
				PlaceStretcher(actor);
			}
		}

		return true;
	}

	protected void PollPendingLoadTransfer()
	{
		if (!IsAuthority() || !IsCarried())
		{
			ClearPendingLoad();
			return;
		}

		m_iPendingLoadAttempts++;

		bool stillInStretcher = m_pPendingLoadPatient && IsPatientInStretcherCompartment(m_pPendingLoadPatient);
		if (!stillInStretcher || m_iPendingLoadAttempts >= LOAD_PLACE_MAX_POLL_ATTEMPTS)
		{
			IEntity actor = m_pPendingLoadActor;
			ClearPendingLoad();
			PlaceStretcher(actor);
		}
	}

	protected void ClearPendingLoad()
	{
		ScriptCallQueue callQueue = GetSafeCallqueue();
		if (callQueue)
			callQueue.Remove(PollPendingLoadTransfer);

		m_pPendingLoadPatient = null;
		m_pPendingLoadVehicle = null;
		m_pPendingLoadSlot = null;
		m_pPendingLoadActor = null;
		m_iPendingLoadAttempts = 0;
	}

	bool UnloadPatientFromVehicle(notnull SCR_ChimeraCharacter patient, notnull BaseCompartmentSlot slot, IEntity actor = null)
	{
		if (IsEditModeSafe() || !IsAuthority() || !Replication.IsServer())
			return false;

		if (HasSecuredPatient() || IsCarried())
			return false;

		if (!slot.IsOccupied() || slot.GetOccupant() != patient)
			return false;

		IEntity vehicle = slot.GetVehicle();
		if (!vehicle)
			vehicle = slot.GetOwner();
		if (!vehicle)
			return false;

		IEntity stretcherOwner = GetOwner();
		if (!stretcherOwner)
			return false;

		float maxVehicleDistM = m_fVehicleSearchRadiusM + 1.5;
		float vehicleDistM = vector.Distance(stretcherOwner.GetOrigin(), vehicle.GetOrigin());
		IEntity slotOwnerEntity = slot.GetOwner();
		if (slotOwnerEntity)
			vehicleDistM = Math.Min(vehicleDistM, vector.Distance(stretcherOwner.GetOrigin(), slotOwnerEntity.GetOrigin()));
		if (vehicleDistM > maxVehicleDistM)
			return false;

		SCR_CompartmentAccessComponent compAccess = SCR_CompartmentAccessComponent.Cast(patient.GetCompartmentAccessComponent());
		if (!compAccess || compAccess.ACE_IsGettingIn() || compAccess.ACE_IsGettingOut())
			return false;

		IEntity owner = GetOwner();
		BaseCompartmentSlot stretcherSlot = GetStretcherPatientSlot();
		if (!owner || !stretcherSlot || stretcherSlot.IsOccupied() || stretcherSlot.IsReserved())
			return false;

		RplId patientId = GetEntityRplId(patient);
		if (!patientId.IsValid())
			return false;

		m_iPatientRplId = patientId;
		UpdateStateFromOccupancy();
		ApplyPatientAttachment(false);
		compAccess.ACE_GetInVehicle(owner, stretcherSlot, true);
		Replication.BumpMe();

		NotifyActor(actor, ENotification.MED82_PATIENT_UNLOADED_VEHICLE);
		return true;
	}


	bool CanFold(IEntity actor, out string cannotPerformReason)
	{
		cannotPerformReason = string.Empty;

		if (HasSecuredPatient())
		{
			cannotPerformReason = "#MED82-FailReason_StretcherOccupied";
			return false;
		}

		if (IsCarried())
		{
			cannotPerformReason = "#MED82-FailReason_StretcherCarried";
			return false;
		}

		if (m_sFoldedStretcherPrefab.IsEmpty())
			return false;

		return true;
	}

	bool FoldStretcher(notnull SCR_ChimeraCharacter actor)
	{
		if (IsEditModeSafe() || !IsAuthority() || !Replication.IsServer() || m_bFolded)
			return false;

		string reason;
		if (!CanFold(actor, reason))
			return false;

		IEntity owner = GetOwner();
		if (!owner || owner.IsDeleted())
			return false;

		Resource foldedRes = Resource.Load(m_sFoldedStretcherPrefab);
		if (!foldedRes || !foldedRes.IsValid())
			return false;

		EntitySpawnParams spawnParams = new EntitySpawnParams();
		spawnParams.TransformMode = ETransformMode.WORLD;
		owner.GetTransform(spawnParams.Transform);

		m_bFolded = true;
		IEntity foldedItem = GetGame().SpawnEntityPrefab(foldedRes, owner.GetWorld(), spawnParams);
		if (!foldedItem)
			return false;

		SCR_InventoryStorageManagerComponent invManager = SCR_InventoryStorageManagerComponent.Cast(actor.FindComponent(SCR_InventoryStorageManagerComponent));
		if (invManager)
		{
			BaseInventoryStorageComponent targetStorage = invManager.FindStorageForItem(foldedItem);
			if (targetStorage)
				invManager.TryInsertItemInStorage(foldedItem, targetStorage);
		}

		NotifyActor(actor, ENotification.MED82_STRETCHER_FOLDED);
		SCR_EntityHelper.DeleteEntityAndChildren(owner);
		return true;
	}

	protected void OnStateReplicated()
	{
	}

	protected void OnPatientReplicated()
	{
		ApplyPatientAttachment(false);

		if (m_iPatientRplId.IsValid() && !m_pPatient)
			ScheduleJIPAttachmentRetry();
	}

	protected void OnCarrierReplicated()
	{
		ApplyCarrierAttachment(false);

		if (m_iCarrierRplId.IsValid() && !m_pCarrier)
			ScheduleJIPAttachmentRetry();
	}

	protected void ApplyPlacedTransform()
	{
		if (!m_bHasPlacedTransform || m_iCarrierRplId.IsValid())
			return;

		IEntity owner = GetOwner();
		if (!owner)
			return;

		vector placeMat[4];
		Math3D.AnglesToMatrix(m_vPlacedAngles, placeMat);
		placeMat[3] = m_vPlacedOrigin;
		owner.SetTransform(placeMat);
		owner.Update();
	}

	protected void OnPlacedTransformReplicated()
	{
		ApplyPlacedTransform();
	}

	protected void RestoreVisualAndAttachmentState(bool instant)
	{
		ApplyCarrierAttachment(instant);
		ApplyPatientAttachment(instant);

		if (!m_iCarrierRplId.IsValid())
			ApplyPlacedTransform();

		if ((m_iCarrierRplId.IsValid() && !m_pCarrier) || (m_iPatientRplId.IsValid() && !m_pPatient))
			ScheduleJIPAttachmentRetry();
		else
		{
			ScriptCallQueue callQueue = GetSafeCallqueue();
			if (callQueue)
				callQueue.Remove(RetryPendingJIPAttachments);
		}
	}

	protected void ScheduleJIPAttachmentRetry()
	{
		m_iJIPAttachRetries = 0;
		ScriptCallQueue callQueue = GetSafeCallqueue();
		if (callQueue)
		{
			callQueue.Remove(RetryPendingJIPAttachments);
			callQueue.CallLater(RetryPendingJIPAttachments, JIP_ATTACH_RETRY_MS, true);
		}
	}

	protected void RetryPendingJIPAttachments()
	{
		m_iJIPAttachRetries++;
		if (m_iCarrierRplId.IsValid() && !m_pCarrier)
			ApplyCarrierAttachment(true);
		if (m_iPatientRplId.IsValid() && !m_pPatient)
			ApplyPatientAttachment(true);

		bool resolved = (!m_iCarrierRplId.IsValid() || m_pCarrier) && (!m_iPatientRplId.IsValid() || m_pPatient);
		if (resolved || m_iJIPAttachRetries >= JIP_ATTACH_MAX_RETRIES)
		{
			ScriptCallQueue callQueue = GetSafeCallqueue();
			if (callQueue)
				callQueue.Remove(RetryPendingJIPAttachments);
		}
	}

	protected void ApplyPatientAttachment(bool instant)
	{
		IEntity owner = GetOwner();
		if (!owner)
			return;

		if (m_pPatient)
		{
			if (IsAuthority())
				DetachPatientAuthorityHandlers();

			if (m_pPatient.GetParent() == owner && !IsPatientInStretcherCompartment(m_pPatient))
				owner.RemoveChild(m_pPatient, true);

			m_pPatient = null;
		}

		if (!m_iPatientRplId.IsValid())
			return;

		SCR_ChimeraCharacter newPatient = ResolveCharacterFromRplId(m_iPatientRplId);
		if (!newPatient)
			return;

		m_pPatient = newPatient;

		if (IsAuthority())
			AttachPatientAuthorityHandlers();
	}

	protected void DisableStretcherCollision(IEntity owner)
	{
		if (!owner || m_aSavedStretcherGeomLayers)
			return;

		Physics phys = owner.GetPhysics();
		if (!phys)
			return;

		m_aSavedStretcherGeomLayers = {};
		int geomCount = phys.GetNumGeoms();
		for (int i = 0; i < geomCount; i++)
			m_aSavedStretcherGeomLayers.Insert(phys.GetGeomInteractionLayer(i));

		phys.SetInteractionLayer(EPhysicsLayerPresets.FireGeo);
	}

	protected void RestoreStretcherCollision(IEntity owner)
	{
		if (!m_aSavedStretcherGeomLayers)
			return;

		if (owner)
		{
			Physics phys = owner.GetPhysics();
			if (phys)
			{
				int geomCount = phys.GetNumGeoms();
				foreach (int i, int layer : m_aSavedStretcherGeomLayers)
				{
					if (i >= geomCount)
						break;

					phys.SetGeomInteractionLayer(i, layer);
				}
			}
		}

		m_aSavedStretcherGeomLayers = null;
	}

	protected void ApplyCarrierAttachment(bool instant)
	{
		IEntity owner = GetOwner();
		if (!owner)
			return;

		if (m_pCarrier)
		{
			DetachCarrierOwnerHandlers();
			if (IsAuthority())
				DetachCarrierAuthorityHandlers();

			if (owner.GetParent() == m_pCarrier)
				m_pCarrier.RemoveChild(owner, true);

			RestoreStretcherCollision(owner);
			owner.Update();
			m_pCarrier = null;
		}

		if (!m_iCarrierRplId.IsValid())
		{
			ApplyPlacedTransform();
			return;
		}

		SCR_ChimeraCharacter newCarrier = ResolveCharacterFromRplId(m_iCarrierRplId);
		if (!newCarrier)
			return;

		m_pCarrier = newCarrier;

		DisableStretcherCollision(owner);
		m_pCarrier.AddChild(owner, -1);
		vector localMat[4];
		Math3D.AnglesToMatrix(m_vCarryLocalAngles, localMat);
		localMat[3] = m_vCarryLocalOffset;
		owner.SetLocalTransform(localMat);
		owner.Update();

		if (IsAuthority())
			AttachCarrierAuthorityHandlers();

		if (SCR_PlayerController.GetLocalControlledEntity() == m_pCarrier)
			AttachCarrierOwnerHandlers();
	}

	protected void AttachPatientAuthorityHandlers()
	{
		if (m_bPatientAuthorityHandlersAttached || !m_pPatient)
			return;

		m_bPatientAuthorityHandlersAttached = true;

		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (gameMode)
			gameMode.GetOnPlayerDisconnected().Insert(OnPatientDisconnected);

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(m_pPatient.GetCharacterController());
		if (controller)
		{
			controller.ACE_SetCarrier(GetOwner());
			controller.m_OnLifeStateChanged.Insert(OnPatientLifeStateChanged);
		}
	}

	protected void DetachPatientAuthorityHandlers()
	{
		if (!m_bPatientAuthorityHandlersAttached)
			return;

		m_bPatientAuthorityHandlersAttached = false;

		if (GetGame())
		{
			SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
			if (gameMode)
				gameMode.GetOnPlayerDisconnected().Remove(OnPatientDisconnected);
		}

		if (!m_pPatient)
			return;

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(m_pPatient.GetCharacterController());
		if (controller)
		{
			controller.m_OnLifeStateChanged.Remove(OnPatientLifeStateChanged);
			if (controller.ACE_GetCarrier() == GetOwner())
				controller.ACE_SetCarrier(null);
		}
	}

	protected void AttachCarrierAuthorityHandlers()
	{
		if (m_bCarrierAuthorityHandlersAttached || !m_pCarrier)
			return;

		m_bCarrierAuthorityHandlersAttached = true;

		IEntity owner = GetOwner();
		if (!owner)
			return;

		SCR_PlayerController carrierPC = null;
		PlayerManager playerManager = GetGame().GetPlayerManager();
		if (playerManager)
			carrierPC = SCR_PlayerController.Cast(playerManager.GetPlayerController(playerManager.GetPlayerIdFromControlledEntity(m_pCarrier)));

		RplComponent rpl = RplComponent.Cast(owner.FindComponent(RplComponent));
		if (carrierPC && rpl)
			rpl.Give(carrierPC.GetRplIdentity());

		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (gameMode)
			gameMode.GetOnPlayerDisconnected().Insert(OnCarrierDisconnected);

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(m_pCarrier.GetCharacterController());
		if (controller)
		{
			controller.ACE_SetCarried(GetOwner());
			controller.m_OnLifeStateChanged.Insert(OnCarrierLifeStateChanged);
		}

		SetEventMask(GetOwner(), EntityEvent.FRAME);
	}

	protected void DetachCarrierAuthorityHandlers()
	{
		if (!m_bCarrierAuthorityHandlersAttached)
			return;

		m_bCarrierAuthorityHandlersAttached = false;

		IEntity owner = GetOwner();
		if (owner)
		{
			RplComponent rpl = RplComponent.Cast(owner.FindComponent(RplComponent));
			if (rpl)
				rpl.Give(RplIdentity.Local());
		}

		if (GetGame())
		{
			SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
			if (gameMode)
				gameMode.GetOnPlayerDisconnected().Remove(OnCarrierDisconnected);
		}

		if (!m_bCarrierOwnerHandlersAttached && GetOwner())
			ClearEventMask(GetOwner(), EntityEvent.FRAME);

		if (!m_pCarrier)
			return;

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(m_pCarrier.GetCharacterController());
		if (controller)
		{
			controller.m_OnLifeStateChanged.Remove(OnCarrierLifeStateChanged);
			if (controller.ACE_GetCarried() == GetOwner())
				controller.ACE_SetCarried(null);
		}
	}

	protected void AttachCarrierOwnerHandlers()
	{
		if (m_bCarrierOwnerHandlersAttached || !m_pCarrier)
			return;

		m_bCarrierOwnerHandlersAttached = true;

		InputManager inputMgr = GetGame().GetInputManager();
		if (inputMgr)
			inputMgr.AddActionListener("ACE_StopCarrying", EActionTrigger.DOWN, OnCarrierReleaseInput);
		SetEventMask(GetOwner(), EntityEvent.FRAME);

		BaseWeaponManagerComponent weaponMgr = m_pCarrier.GetWeaponManager();
		if (weaponMgr)
			weaponMgr.m_OnWeaponChangeStartedInvoker.Insert(OnCarrierWeaponSelected);

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(m_pCarrier.GetCharacterController());
		if (!controller)
			return;

		controller.SelectWeapon(null);
		if (controller.GetStance() == ECharacterStance.PRONE)
			controller.SetStanceChange(ECharacterStanceChange.STANCECHANGE_TOCROUCH);
	}

	protected void DetachCarrierOwnerHandlers()
	{
		if (!m_bCarrierOwnerHandlersAttached)
			return;

		m_bCarrierOwnerHandlersAttached = false;

		if (GetGame())
		{
			InputManager inputMgr = GetGame().GetInputManager();
			if (inputMgr)
				inputMgr.RemoveActionListener("ACE_StopCarrying", EActionTrigger.DOWN, OnCarrierReleaseInput);
		}

		if (!m_bCarrierAuthorityHandlersAttached && GetOwner())
			ClearEventMask(GetOwner(), EntityEvent.FRAME);

		if (!m_pCarrier)
			return;

		BaseWeaponManagerComponent weaponMgr = m_pCarrier.GetWeaponManager();
		if (weaponMgr)
			weaponMgr.m_OnWeaponChangeStartedInvoker.Remove(OnCarrierWeaponSelected);
	}

	override protected void EOnFrame(IEntity owner, float timeSlice)
	{
		super.EOnFrame(owner, timeSlice);

		if (m_bCarrierAuthorityHandlersAttached && m_pCarrier)
		{
			if (m_pCarrier.IsInVehicle())
			{
				PlaceStretcher(m_pCarrier);
				return;
			}
		}

		if (!m_bCarrierOwnerHandlersAttached)
			return;

		InputManager inputMgr = GetGame().GetInputManager();
		if (!inputMgr)
			return;

		float forwardInput = inputMgr.GetActionValue("CharacterForward");
		float rightInput = inputMgr.GetActionValue("CharacterRight");

		float inputMagnitude = Vector(forwardInput, 0, rightInput).Length();
		if (inputMagnitude > m_fCarrierSpeedLimit && inputMagnitude > 0.001)
		{
			inputMgr.SetActionValue("CharacterForward", forwardInput * m_fCarrierSpeedLimit / inputMagnitude);
			inputMgr.SetActionValue("CharacterRight", rightInput * m_fCarrierSpeedLimit / inputMagnitude);
		}

		inputMgr.SetActionValue("CharacterSprint", 0);
		inputMgr.SetActionValue("CharacterJump", 0);
		inputMgr.SetActionValue("CharacterProne", 0);
		inputMgr.SetActionValue("CharacterStandProneToggle", 0);
	}

	protected void OnCarrierLifeStateChanged(ECharacterLifeState previousLifeState, ECharacterLifeState newLifeState)
	{
		if (newLifeState != ECharacterLifeState.ALIVE)
			PlaceStretcher(m_pCarrier);
	}

	protected void OnCarrierDisconnected(int playerId, KickCauseCode cause, int timeout)
	{
		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (!playerMgr)
			return;

		IEntity player = playerMgr.GetPlayerControlledEntity(playerId);
		if (player == m_pCarrier)
			PlaceStretcher(m_pCarrier);
	}

	protected void OnPatientLifeStateChanged(ECharacterLifeState previousLifeState, ECharacterLifeState newLifeState)
	{
		if (newLifeState == ECharacterLifeState.DEAD)
			UnsecurePatient(null, true);
	}

	protected void OnPatientDisconnected(int playerId, KickCauseCode cause, int timeout)
	{
		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (!playerMgr)
			return;

		IEntity player = playerMgr.GetPlayerControlledEntity(playerId);
		if (player == m_pPatient)
			UnsecurePatient(null, true);
	}

	protected void OnCarrierWeaponSelected(BaseWeaponComponent newWeaponSlot)
	{
		if (newWeaponSlot)
			Rpc(RpcAsk_PlaceStretcher);
	}

	protected void OnCarrierReleaseInput()
	{
		Rpc(RpcAsk_PlaceStretcher);
	}

	override bool RplSave(ScriptBitWriter writer)
	{
		writer.WriteInt(m_iState);
		writer.WriteRplId(m_iPatientRplId);
		writer.WriteRplId(m_iCarrierRplId);
		writer.WriteVector(m_vPlacedOrigin);
		writer.WriteVector(m_vPlacedAngles);
		writer.WriteBool(m_bHasPlacedTransform);
		return true;
	}

	override bool RplLoad(ScriptBitReader reader)
	{
		reader.ReadInt(m_iState);
		reader.ReadRplId(m_iPatientRplId);
		reader.ReadRplId(m_iCarrierRplId);
		reader.ReadVector(m_vPlacedOrigin);
		reader.ReadVector(m_vPlacedAngles);
		reader.ReadBool(m_bHasPlacedTransform);
		RestoreVisualAndAttachmentState(true);
		return true;
	}
}
