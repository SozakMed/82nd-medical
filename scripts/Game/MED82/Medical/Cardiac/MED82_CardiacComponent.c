// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU GPL v2 or later; see LICENSE.
// ABSOLUTELY NO WARRANTY; see LICENSE for details.

sealed class MED82_CardiacComponentClass : ScriptComponentClass
{
}

sealed class MED82_CardiacComponent : ScriptComponent
{
	protected static const float BRADYCARDIA_THRESHOLD_BPM = 55.0;
	protected static const float TACHYCARDIA_THRESHOLD_BPM = 110.0;
	protected static const int ASYSTOLE_CPR_ROUNDS_PER_CHECK = 3;

	[RplProp()]
	protected MED82_ECardiacRhythm m_eRhythm = MED82_ECardiacRhythm.SINUS;

	protected static const ResourceName AED_PADS_VISUAL_PREFAB = "{6EF5C10000000401}Prefabs/Props/Medical/MED82_AEDPads_Visual.et";
	protected static const ResourceName AED_DEPLOYED_VISUAL_PREFAB = "{6EF5C10000000431}Prefabs/Props/Medical/MED82_AED_Deployed.et";
	protected static const string AED_PADS_BONE_NAME = "Spine4";
	protected static const string AED_PADS_FALLBACK_BONE_NAME = "Spine3";
	protected static const vector AED_PADS_OFFSET_ARMORED = "0 0.02 0.215";
	protected static const vector AED_PADS_OFFSET_VEST = "0 0.02 0.195";
	protected static const vector AED_PADS_OFFSET_UNARMORED = "0 0.02 0.165";

	[RplProp(onRplName: "OnAEDPadsAttachedChanged")]
	protected bool m_bAEDPadsAttached = false;

	[RplProp(onRplName: "OnAEDDeployedOnlyChanged")]
	protected bool m_bAEDDeployedOnly = false;

	protected IEntity m_pAEDPadsVisual;
	protected IEntity m_pAEDDeployedVisual;
	protected RplId m_BoundAEDId = RplId.Invalid();

	protected static const ResourceName AED_AUDIO_PROJECT = "{6EF5D30000000010}Sounds/Medical/MED82_AED.acp";
	protected static const float AED_CHARGE_DURATION_SECONDS = 2.35;
	protected static const float AED_CHARGED_HOLD_SECONDS = 30.0;

	[RplProp(onRplName: "OnAEDChargeStateChanged")]
	protected MED82_EAEDChargeState m_eAEDChargeState = MED82_EAEDChargeState.IDLE;

	protected AudioHandle m_AEDChargeSoundHandle = AudioHandle.Invalid;
	protected MED82_EAEDChargeState m_eLastAudioChargeState = MED82_EAEDChargeState.IDLE;

	protected float m_fLastShockWorldTime = -999999.0;

	[RplProp()]
	protected bool m_bShockOnCooldown = false;

	[RplProp()]
	protected int m_iShockCount = 0;

	protected bool m_bRhythmDetermined = false;
	protected int m_iArrestEpiDoses = 0;
	protected bool m_bAmiodaroneActive = false;
	protected float m_fLidocaineBoost = 0.0;
	protected int m_iCPRRoundsCompleted = 0;

	override protected void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		SetEventMask(owner, EntityEvent.INIT);
	}

	override protected void EOnInit(IEntity owner)
	{
		super.EOnInit(owner);

		if (!GetGame().InPlayMode())
			return;

		SyncAEDPadsVisual();

		ScriptedInventoryStorageManagerComponent invMgr = ScriptedInventoryStorageManagerComponent.Cast(owner.FindComponent(ScriptedInventoryStorageManagerComponent));
		if (invMgr)
		{
			invMgr.m_OnItemAddedInvoker.Insert(OnOwnerInventoryChanged);
			invMgr.m_OnItemRemovedInvoker.Insert(OnOwnerInventoryChanged);
		}

		if (!Replication.IsServer())
			return;

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(owner.FindComponent(SCR_CharacterControllerComponent));
		if (controller)
			controller.m_OnLifeStateChanged.Insert(OnLifeStateChanged);
	}

	override protected void OnDelete(IEntity owner)
	{
		if (Replication.IsServer())
			ReleaseBoundAED();
		DestroyAEDPadsVisual();
		StopAEDChargeSoundLocal();

		if (GetGame())
		{
			ScriptCallQueue callQueue = GetGame().GetCallqueue();
			if (callQueue)
			{
				callQueue.Remove(OnShockCooldownExpired);
				callQueue.Remove(OnAEDChargeComplete);
				callQueue.Remove(OnAEDChargeExpired);
				callQueue.Remove(UpdateAEDPadsVisualOffset);
			}
		}

		if (owner)
		{
			SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(owner.FindComponent(SCR_CharacterControllerComponent));
			if (controller)
				controller.m_OnLifeStateChanged.Remove(OnLifeStateChanged);

			ScriptedInventoryStorageManagerComponent invMgr = ScriptedInventoryStorageManagerComponent.Cast(owner.FindComponent(ScriptedInventoryStorageManagerComponent));
			if (invMgr)
			{
				invMgr.m_OnItemAddedInvoker.Remove(OnOwnerInventoryChanged);
				invMgr.m_OnItemRemovedInvoker.Remove(OnOwnerInventoryChanged);
			}
		}

		super.OnDelete(owner);
	}

	protected void OnLifeStateChanged(ECharacterLifeState previousLifeState, ECharacterLifeState newLifeState)
	{
		if (!Replication.IsServer())
			return;

		if (newLifeState == ECharacterLifeState.DEAD)
			ResetCardiacState();
	}

	void OnVitalStateChanged(ACE_Medical_EVitalStateID previousState, ACE_Medical_EVitalStateID newState)
	{
		if (!Replication.IsServer())
			return;

		bool wasArrest = (previousState == ACE_Medical_EVitalStateID.CARDIAC_ARREST || previousState == ACE_Medical_EVitalStateID.RESUSCITATION);
		bool isArrest = (newState == ACE_Medical_EVitalStateID.CARDIAC_ARREST || newState == ACE_Medical_EVitalStateID.RESUSCITATION);

		if (!wasArrest && isArrest)
		{
			m_iArrestEpiDoses = 0;
			m_bAmiodaroneActive = false;
			m_fLidocaineBoost = 0.0;
			m_iCPRRoundsCompleted = 0;

			if (!m_bRhythmDetermined)
				SetRhythmInternal(MED82_ECardiacRhythm.ASYSTOLE);

			if (newState == ACE_Medical_EVitalStateID.RESUSCITATION)
				EnsureArrestRhythmDetermined();

			return;
		}

		if (wasArrest && !isArrest)
		{
			ClearArrestTracking();
			UpdateRhythmFromVitals();
			return;
		}

		if (newState == ACE_Medical_EVitalStateID.RESUSCITATION)
		{
			EnsureArrestRhythmDetermined();
			return;
		}

		if (!isArrest)
			UpdateRhythmFromVitals();
	}

	void OnCPRStarted()
	{
		if (!Replication.IsServer())
			return;

		IEntity owner = GetOwner();
		if (!owner)
			return;

		ACE_Medical_VitalsComponent vitals = ACE_Medical_VitalsComponent.Cast(owner.FindComponent(ACE_Medical_VitalsComponent));
		if (!vitals)
			return;

		ACE_Medical_EVitalStateID state = vitals.GetVitalStateID();
		if (state == ACE_Medical_EVitalStateID.CARDIAC_ARREST || state == ACE_Medical_EVitalStateID.RESUSCITATION)
			EnsureArrestRhythmDetermined();
	}

	void EnsureArrestRhythmDetermined()
	{
		if (!Replication.IsServer() || m_bRhythmDetermined)
			return;

		IEntity owner = GetOwner();
		if (!owner)
			return;

		ACE_Medical_VitalsComponent vitals = ACE_Medical_VitalsComponent.Cast(owner.FindComponent(ACE_Medical_VitalsComponent));
		if (!vitals)
			return;

		ACE_Medical_EVitalStateID state = vitals.GetVitalStateID();
		if (state != ACE_Medical_EVitalStateID.CARDIAC_ARREST && state != ACE_Medical_EVitalStateID.RESUSCITATION)
			return;

		m_bRhythmDetermined = true;
		SetRhythmInternal(RollInitialArrestRhythm());
	}

	void UpdateRhythmFromVitals()
	{
		if (!Replication.IsServer())
			return;

		IEntity owner = GetOwner();
		if (!owner)
			return;

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(owner.FindComponent(SCR_CharacterControllerComponent));
		if (controller && controller.GetLifeState() == ECharacterLifeState.DEAD)
		{
			SetRhythmInternal(MED82_ECardiacRhythm.ASYSTOLE);
			return;
		}

		ACE_Medical_VitalsComponent vitals = ACE_Medical_VitalsComponent.Cast(owner.FindComponent(ACE_Medical_VitalsComponent));
		if (!vitals)
			return;

		ACE_Medical_EVitalStateID vitalState = vitals.GetVitalStateID();
		if (vitalState == ACE_Medical_EVitalStateID.CARDIAC_ARREST || vitalState == ACE_Medical_EVitalStateID.RESUSCITATION)
		{
			EnsureArrestRhythmDetermined();
			if (m_eRhythm == MED82_ECardiacRhythm.PEA)
				SetRhythmInternal(MED82_ECardiacRhythm.ASYSTOLE);
			return;
		}

		float hr = vitals.GetHeartRate();
		if (hr < BRADYCARDIA_THRESHOLD_BPM)
			SetRhythmInternal(MED82_ECardiacRhythm.SINUS_BRADYCARDIA);
		else if (hr > TACHYCARDIA_THRESHOLD_BPM)
			SetRhythmInternal(MED82_ECardiacRhythm.SINUS_TACHYCARDIA);
		else
			SetRhythmInternal(MED82_ECardiacRhythm.SINUS);
	}

	void OnEpinephrineAdministered()
	{
		if (!Replication.IsServer())
			return;

		IEntity owner = GetOwner();
		if (!owner)
			return;

		ACE_Medical_VitalsComponent vitals = ACE_Medical_VitalsComponent.Cast(owner.FindComponent(ACE_Medical_VitalsComponent));
		if (!vitals)
			return;

		ACE_Medical_EVitalStateID state = vitals.GetVitalStateID();
		if (state == ACE_Medical_EVitalStateID.CARDIAC_ARREST || state == ACE_Medical_EVitalStateID.RESUSCITATION)
			m_iArrestEpiDoses++;
	}

	void OnAmiodaroneAdministered()
	{
		if (!Replication.IsServer())
			return;

		m_bAmiodaroneActive = true;

		float bradyChance = MED82_Settings.m_fAmiodaroneBradycardiaChance;

		if (Math.RandomFloat(0.0, 1.0) < bradyChance)
		{
			IEntity owner = GetOwner();
			if (owner)
			{
				ACE_Medical_VitalsComponent vitals = ACE_Medical_VitalsComponent.Cast(owner.FindComponent(ACE_Medical_VitalsComponent));
				if (vitals)
					vitals.MED82_InduceDrugBradycardia(Math.RandomFloatInclusive(15.0, 20.0));
			}
		}
	}

	void OnLidocaineAdministered()
	{
		if (!Replication.IsServer())
			return;

		m_fLidocaineBoost = Math.RandomFloatInclusive(0.10, 0.12);

		float bradyChance = MED82_Settings.m_fLidocaineBradycardiaChance;

		if (Math.RandomFloat(0.0, 1.0) < bradyChance)
		{
			IEntity owner = GetOwner();
			if (owner)
			{
				ACE_Medical_VitalsComponent vitals = ACE_Medical_VitalsComponent.Cast(owner.FindComponent(ACE_Medical_VitalsComponent));
				if (vitals)
					vitals.MED82_InduceDrugBradycardia(Math.RandomFloatInclusive(15.0, 20.0));
			}
		}
	}

	bool OnCPRRoundCompleted(ACE_Medical_CharacterContext context)
	{
		if (!Replication.IsServer())
			return false;

		EnsureArrestRhythmDetermined();

		if (m_eRhythm == MED82_ECardiacRhythm.PEA)
			SetRhythmInternal(MED82_ECardiacRhythm.ASYSTOLE);

		float epiBoost = 0.05 * m_iArrestEpiDoses;

		if (!IsShockableRhythm())
		{
			m_iCPRRoundsCompleted++;
			if (Math.Mod(m_iCPRRoundsCompleted, ASYSTOLE_CPR_ROUNDS_PER_CHECK) != 0)
				return false;

			float directRoscChance = Math.Clamp(0.15 + epiBoost, 0.05, 0.75);
			if (Math.RandomFloat(0.0, 1.0) < directRoscChance)
				return true;

			float convertToVFChance = Math.Clamp(0.35 + epiBoost, 0.10, 0.85);
			if (Math.RandomFloat(0.0, 1.0) < convertToVFChance)
			{
				if (Math.RandomFloat(0.0, 1.0) < 0.65)
					SetRhythmInternal(MED82_ECardiacRhythm.VF);
				else
					SetRhythmInternal(MED82_ECardiacRhythm.VT);
			}

			return false;
		}

		float shockableCprChance = Math.Clamp(0.20 + epiBoost, 0.05, 0.80);
		return Math.RandomFloat(0.0, 1.0) < shockableCprChance;
	}

	void OnCPRAchievedROSC(ACE_Medical_CharacterContext context)
	{
		if (!Replication.IsServer() || !context || !context.m_pBloodHitZone || !context.m_pVitals)
			return;

		float largeLossThreshold = context.m_pBloodHitZone.GetDamageStateThreshold(ACE_Medical_EBloodState.CLASS_3_HEMORRHAGE);
		float bloodScaled = context.m_pBloodHitZone.GetHealthScaled();

		if (bloodScaled < largeLossThreshold)
		{
			float relapseChance = 0.65;
			if (bloodScaled <= context.m_pBloodHitZone.GetDamageStateThreshold(ACE_Medical_EBloodState.FATAL))
				relapseChance = 0.90;

			if (Math.RandomFloat(0.0, 1.0) < relapseChance)
			{
				m_bRhythmDetermined = true;
				m_iCPRRoundsCompleted = 0;
				SetRhythmInternal(MED82_ECardiacRhythm.ASYSTOLE);
				context.m_pVitals.SetVitalStateID(ACE_Medical_EVitalStateID.CARDIAC_ARREST);
				return;
			}
		}

		ClearArrestTracking();
		SetRhythmInternal(MED82_ECardiacRhythm.SINUS);
	}

	MED82_ECardiacRhythm GetRhythm()
	{
		return m_eRhythm;
	}

	int GetArrestEpinephrineDoses()
	{
		return m_iArrestEpiDoses;
	}

	bool AreAEDPadsAttached()
	{
		return m_bAEDPadsAttached;
	}

	bool IsAEDDeployedOnly()
	{
		return m_bAEDDeployedOnly;
	}

	int GetShockCount()
	{
		return m_iShockCount;
	}

	float GetLastShockWorldTime()
	{
		return m_fLastShockWorldTime;
	}

	bool IsShockableRhythm()
	{
		return m_eRhythm == MED82_ECardiacRhythm.VF || m_eRhythm == MED82_ECardiacRhythm.VT;
	}

	static bool IsArrestRhythm(MED82_ECardiacRhythm rhythm)
	{
		return rhythm == MED82_ECardiacRhythm.VF
			|| rhythm == MED82_ECardiacRhythm.VT
			|| rhythm == MED82_ECardiacRhythm.PEA
			|| rhythm == MED82_ECardiacRhythm.ASYSTOLE;
	}

	bool IsShockOffCooldown()
	{
		if (!Replication.IsServer())
			return !m_bShockOnCooldown;

		if (m_fLastShockWorldTime <= 0.0)
			return true;

		IEntity owner = GetOwner();
		if (!owner || !owner.GetWorld())
			return true;

		float cooldownMs = MED82_Settings.m_fShockCooldownSeconds * 1000.0;

		BaseWorld world = owner.GetWorld();
		if (!world)
			return true;

		float nowMs = world.GetWorldTime();
		return (nowMs - m_fLastShockWorldTime) >= cooldownMs;
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RpcDo_SyncAEDPadsAttached(bool attached)
	{
		m_bAEDPadsAttached = attached;
		m_bAEDDeployedOnly = false;
		SyncAEDPadsVisual();
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RpcDo_SyncAEDDeployedOnly(bool deployed)
	{
		m_bAEDDeployedOnly = deployed;
		SyncAEDPadsVisual();
	}

	protected void OnAEDPadsAttachedChanged()
	{
		SyncAEDPadsVisual();
	}

	protected void OnAEDDeployedOnlyChanged()
	{
		SyncAEDPadsVisual();
	}

	protected vector GetAEDPadsLocalOffset(notnull IEntity owner)
	{
		EquipedLoadoutStorageComponent loadout = EquipedLoadoutStorageComponent.Cast(owner.FindComponent(EquipedLoadoutStorageComponent));
		if (loadout)
		{
			if (loadout.GetClothFromArea(LoadoutArmoredVestSlotArea))
				return AED_PADS_OFFSET_ARMORED;
			if (loadout.GetClothFromArea(LoadoutVestArea))
				return AED_PADS_OFFSET_VEST;
		}
		return AED_PADS_OFFSET_UNARMORED;
	}

	protected void UpdateAEDPadsVisualOffset()
	{
		if (!m_bAEDPadsAttached || !m_pAEDPadsVisual || m_pAEDPadsVisual.IsDeleted())
			return;

		IEntity owner = GetOwner();
		if (!owner)
			return;

		vector localMat[4];
		Math3D.MatrixIdentity4(localMat);
		localMat[3] = GetAEDPadsLocalOffset(owner);
		m_pAEDPadsVisual.SetLocalTransform(localMat);
		m_pAEDPadsVisual.Update();
	}

	protected void OnOwnerInventoryChanged(IEntity item, BaseInventoryStorageComponent storageOwner)
	{
		if (!m_bAEDPadsAttached || !m_pAEDPadsVisual || m_pAEDPadsVisual.IsDeleted())
			return;

		if (storageOwner && !EquipedLoadoutStorageComponent.Cast(storageOwner))
			return;

		UpdateAEDPadsVisualOffset();
	}

	protected void DestroyAEDPadsEntityOnly()
	{
		if (!m_pAEDPadsVisual)
			return;

		IEntity owner = GetOwner();
		if (owner && !m_pAEDPadsVisual.IsDeleted())
			owner.RemoveChild(m_pAEDPadsVisual, true);

		if (!m_pAEDPadsVisual.IsDeleted())
			SCR_EntityHelper.DeleteEntityAndChildren(m_pAEDPadsVisual);

		m_pAEDPadsVisual = null;
	}

	protected void SyncAEDPadsVisual()
	{
		if (System.IsConsoleApp() || !GetGame() || !GetGame().InPlayMode())
			return;

		if (!m_bAEDPadsAttached && !m_bAEDDeployedOnly)
		{
			DestroyAEDPadsVisual();
			return;
		}

		if (!m_bAEDPadsAttached)
			DestroyAEDPadsEntityOnly();

		IEntity owner = GetOwner();
		if (!owner)
			return;

		if (m_bAEDPadsAttached && (!m_pAEDPadsVisual || m_pAEDPadsVisual.IsDeleted()))
		{
			Animation anim = owner.GetAnimation();
			if (anim)
			{
				TNodeId pivotIndex = anim.GetBoneIndex(AED_PADS_BONE_NAME);
				if (pivotIndex < 0)
					pivotIndex = anim.GetBoneIndex(AED_PADS_FALLBACK_BONE_NAME);
				if (pivotIndex >= 0)
				{
					Resource res = Resource.Load(AED_PADS_VISUAL_PREFAB);
					if (res && res.IsValid())
					{
						m_pAEDPadsVisual = GetGame().SpawnEntityPrefabLocal(res, owner.GetWorld());
						if (m_pAEDPadsVisual)
						{
							owner.AddChild(m_pAEDPadsVisual, pivotIndex, EAddChildFlags.AUTO_TRANSFORM);
							UpdateAEDPadsVisualOffset();
						}
					}
				}
			}
		}
		else if (m_bAEDPadsAttached && m_pAEDPadsVisual && !m_pAEDPadsVisual.IsDeleted())
		{
			UpdateAEDPadsVisualOffset();
		}

		if (!m_pAEDDeployedVisual || m_pAEDDeployedVisual.IsDeleted())
		{
			Resource deployedRes = Resource.Load(AED_DEPLOYED_VISUAL_PREFAB);
			if (deployedRes && deployedRes.IsValid())
			{
				vector patientMat[4];
				owner.GetWorldTransform(patientMat);
				vector rightXZ = Vector(patientMat[0][0], 0.0, patientMat[0][2]);
				if (rightXZ.LengthSq() < 0.001)
					rightXZ = Vector(1.0, 0.0, 0.0);
				rightXZ.Normalize();

				vector fwdXZ = Vector(patientMat[2][0], 0.0, patientMat[2][2]);
				if (fwdXZ.LengthSq() < 0.001)
					fwdXZ = Vector(0.0, 0.0, 1.0);
				fwdXZ.Normalize();

				vector deployPos = patientMat[3] + rightXZ * 0.56 + fwdXZ * 0.08;
				BaseWorld world = owner.GetWorld();
				if (world)
				{
					float surfY = world.GetSurfaceY(deployPos[0], deployPos[2]);
					if (Math.AbsFloat(surfY - patientMat[3][1]) < 0.6)
						deployPos[1] = surfY;
				}

				EntitySpawnParams spawnParams = new EntitySpawnParams();
				spawnParams.TransformMode = ETransformMode.WORLD;
				// Orient open AED with +X lead wires pointing back toward patient torso (-rightXZ)
				Math3D.DirectionAndUpMatrix(-fwdXZ, vector.Up, spawnParams.Transform);
				spawnParams.Transform[3] = deployPos;

				m_pAEDDeployedVisual = GetGame().SpawnEntityPrefabLocal(deployedRes, world, spawnParams);
			}
		}
	}

	protected void DestroyAEDPadsVisual()
	{
		if (m_pAEDPadsVisual)
		{
			IEntity owner = GetOwner();
			if (owner && !m_pAEDPadsVisual.IsDeleted())
				owner.RemoveChild(m_pAEDPadsVisual, true);

			if (!m_pAEDPadsVisual.IsDeleted())
				SCR_EntityHelper.DeleteEntityAndChildren(m_pAEDPadsVisual);

			m_pAEDPadsVisual = null;
		}

		if (m_pAEDDeployedVisual)
		{
			if (!m_pAEDDeployedVisual.IsDeleted())
				SCR_EntityHelper.DeleteEntityAndChildren(m_pAEDDeployedVisual);

			m_pAEDDeployedVisual = null;
		}
	}

	void SetBoundAED(MED82_AEDComponent aedComp)
	{
		if (!Replication.IsServer())
			return;

		if (!aedComp)
		{
			m_BoundAEDId = RplId.Invalid();
			return;
		}

		IEntity aedEntity = aedComp.GetOwner();
		if (!aedEntity)
			return;

		RplComponent rpl = RplComponent.Cast(aedEntity.FindComponent(RplComponent));
		if (rpl)
			m_BoundAEDId = rpl.Id();
		else
			m_BoundAEDId = Replication.FindItemId(aedEntity);
	}

	void ReleaseBoundAED()
	{
		if (!Replication.IsServer() || !m_BoundAEDId.IsValid())
			return;

		RplId aedId = m_BoundAEDId;
		m_BoundAEDId = RplId.Invalid();

		Managed item = Replication.FindItem(aedId);
		IEntity aedEntity = null;
		RplComponent rpl = RplComponent.Cast(item);
		if (rpl)
			aedEntity = rpl.GetEntity();
		else
			aedEntity = IEntity.Cast(item);

		if (!aedEntity || aedEntity.IsDeleted())
			return;

		MED82_AEDComponent aedComp = MED82_AEDComponent.Cast(aedEntity.FindComponent(MED82_AEDComponent));
		if (aedComp)
			aedComp.ClearBoundPatient();
	}

	void SetAEDDeployedOnly(bool deployed)
	{
		if (!Replication.IsServer())
			return;

		if (deployed && m_bAEDPadsAttached)
			return;

		if (m_bAEDDeployedOnly == deployed)
			return;

		m_bAEDDeployedOnly = deployed;
		if (!deployed && !m_bAEDPadsAttached)
			ReleaseBoundAED();
		Replication.BumpMe();
		Rpc(RpcDo_SyncAEDDeployedOnly, deployed);
		SyncAEDPadsVisual();
	}

	bool SetAEDPadsAttached(bool attached)
	{
		if (!Replication.IsServer())
			return false;

		if (m_bAEDPadsAttached == attached)
		{
			if (!attached && m_bAEDDeployedOnly)
				SetAEDDeployedOnly(false);
			return false;
		}

		m_bAEDPadsAttached = attached;
		m_bAEDDeployedOnly = false;
		if (!attached)
		{
			CancelAEDCharging();
			ReleaseBoundAED();
		}
		Replication.BumpMe();
		Rpc(RpcDo_SyncAEDPadsAttached, attached);
		SyncAEDPadsVisual();
		return true;
	}

	MED82_EAEDChargeState GetAEDChargeState()
	{
		return m_eAEDChargeState;
	}

	bool IsAEDCharging()
	{
		return m_eAEDChargeState == MED82_EAEDChargeState.CHARGING;
	}

	bool IsAEDCharged()
	{
		return m_eAEDChargeState == MED82_EAEDChargeState.CHARGED;
	}

	bool StartAEDCharging()
	{
		if (!Replication.IsServer())
			return false;

		IEntity owner = GetOwner();
		if (!owner || !m_bAEDPadsAttached || !IsShockOffCooldown())
			return false;

		if (m_eAEDChargeState != MED82_EAEDChargeState.IDLE)
			return false;

		SCR_ChimeraCharacter ownerChar = SCR_ChimeraCharacter.Cast(owner);
		if (ownerChar)
		{
			SCR_CharacterControllerComponent ownerCtrl = SCR_CharacterControllerComponent.Cast(ownerChar.GetCharacterController());
			if (ownerCtrl && ownerCtrl.GetLifeState() == ECharacterLifeState.DEAD)
				return false;
		}

		m_eAEDChargeState = MED82_EAEDChargeState.CHARGING;
		Replication.BumpMe();
		Rpc(RpcDo_SyncAEDChargeState, m_eAEDChargeState);
		ApplyAEDChargeAudioLocal(m_eAEDChargeState);

		if (GetGame())
		{
			ScriptCallQueue callQueue = GetGame().GetCallqueue();
			if (callQueue)
			{
				callQueue.Remove(OnAEDChargeComplete);
				callQueue.Remove(OnAEDChargeExpired);
				callQueue.CallLater(OnAEDChargeComplete, Math.Round(AED_CHARGE_DURATION_SECONDS * 1000.0), false);
			}
		}

		return true;
	}

	void CancelAEDCharging()
	{
		if (!Replication.IsServer())
			return;

		if (GetGame())
		{
			ScriptCallQueue callQueue = GetGame().GetCallqueue();
			if (callQueue)
			{
				callQueue.Remove(OnAEDChargeComplete);
				callQueue.Remove(OnAEDChargeExpired);
			}
		}

		if (m_eAEDChargeState == MED82_EAEDChargeState.IDLE)
			return;

		m_eAEDChargeState = MED82_EAEDChargeState.IDLE;
		Replication.BumpMe();
		Rpc(RpcDo_SyncAEDChargeState, m_eAEDChargeState);
		ApplyAEDChargeAudioLocal(m_eAEDChargeState);
	}

	protected void OnAEDChargeComplete()
	{
		if (!Replication.IsServer())
			return;

		if (m_eAEDChargeState != MED82_EAEDChargeState.CHARGING || !m_bAEDPadsAttached)
		{
			CancelAEDCharging();
			return;
		}

		m_eAEDChargeState = MED82_EAEDChargeState.CHARGED;
		Replication.BumpMe();
		Rpc(RpcDo_SyncAEDChargeState, m_eAEDChargeState);
		ApplyAEDChargeAudioLocal(m_eAEDChargeState);

		if (GetGame())
		{
			ScriptCallQueue callQueue = GetGame().GetCallqueue();
			if (callQueue)
			{
				callQueue.Remove(OnAEDChargeExpired);
				callQueue.CallLater(OnAEDChargeExpired, Math.Round(AED_CHARGED_HOLD_SECONDS * 1000.0), false);
			}
		}
	}

	protected void OnAEDChargeExpired()
	{
		CancelAEDCharging();
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RpcDo_SyncAEDChargeState(MED82_EAEDChargeState state)
	{
		m_eAEDChargeState = state;
		ApplyAEDChargeAudioLocal(state);
	}

	protected void OnAEDChargeStateChanged()
	{
		ApplyAEDChargeAudioLocal(m_eAEDChargeState);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RpcDo_PlayAEDShockSound()
	{
		PlayAED3DSoundLocal("SOUND_MED82_AED_SHOCK");
	}

	protected void StopAEDChargeSoundLocal()
	{
		if (m_AEDChargeSoundHandle != AudioHandle.Invalid)
		{
			AudioSystem.TerminateSound(m_AEDChargeSoundHandle);
			m_AEDChargeSoundHandle = AudioHandle.Invalid;
		}
	}

	protected AudioHandle PlayAED3DSoundLocal(string eventName)
	{
		if (System.IsConsoleApp())
			return AudioHandle.Invalid;

		IEntity owner = GetOwner();
		if (!owner)
			return AudioHandle.Invalid;

		vector mat[4];
		owner.GetWorldTransform(mat);
		return AudioSystem.PlayEvent(AED_AUDIO_PROJECT, eventName, mat);
	}

	protected void ApplyAEDChargeAudioLocal(MED82_EAEDChargeState state)
	{
		if (state == m_eLastAudioChargeState)
			return;

		m_eLastAudioChargeState = state;

		if (state == MED82_EAEDChargeState.CHARGING)
		{
			StopAEDChargeSoundLocal();
			m_AEDChargeSoundHandle = PlayAED3DSoundLocal("SOUND_MED82_AED_CHARGE");
		}
		else if (state == MED82_EAEDChargeState.CHARGED)
		{
			StopAEDChargeSoundLocal();
			PlayAED3DSoundLocal("SOUND_MED82_AED_CHARGED");
		}
		else
		{
			StopAEDChargeSoundLocal();
		}
	}

	bool HasAEDDeployedVisual()
	{
		return m_bAEDPadsAttached || m_bAEDDeployedOnly || (m_pAEDDeployedVisual && !m_pAEDDeployedVisual.IsDeleted());
	}

	MED82_EShockResult TryDeliverShock(IEntity medic)
	{
		if (!Replication.IsServer())
			return MED82_EShockResult.FAILED_INVALID;

		IEntity owner = GetOwner();
		if (!owner || !m_bAEDPadsAttached)
			return MED82_EShockResult.FAILED_INVALID;

		SCR_ChimeraCharacter ownerChar = SCR_ChimeraCharacter.Cast(owner);
		if (ownerChar)
		{
			SCR_CharacterControllerComponent ownerCtrl = SCR_CharacterControllerComponent.Cast(ownerChar.GetCharacterController());
			if (ownerCtrl && ownerCtrl.GetLifeState() == ECharacterLifeState.DEAD)
				return MED82_EShockResult.FAILED_INVALID;
		}

		if (!IsShockOffCooldown())
			return MED82_EShockResult.ON_COOLDOWN;

		EnsureArrestRhythmDetermined();
		UpdateRhythmFromVitals();

		ACE_Medical_VitalsComponent vitals = ACE_Medical_VitalsComponent.Cast(owner.FindComponent(ACE_Medical_VitalsComponent));
		if (!vitals)
			return MED82_EShockResult.FAILED_INVALID;

		bool allowInduceVF = MED82_Settings.m_bAllowShockHealthyInduceVF;
		float baseRoscChance = MED82_Settings.m_fDefibBaseROSCChance;

		ACE_Medical_EVitalStateID vitalState = vitals.GetVitalStateID();
		bool inArrest = (vitalState == ACE_Medical_EVitalStateID.CARDIAC_ARREST || vitalState == ACE_Medical_EVitalStateID.RESUSCITATION);
		if (!inArrest && !allowInduceVF)
		{
			CancelAEDCharging();
			return MED82_EShockResult.NO_SHOCK_ADVISED;
		}

		if (inArrest && !IsShockableRhythm())
		{
			CancelAEDCharging();
			return MED82_EShockResult.NO_SHOCK_ADVISED;
		}

		BaseWorld world = owner.GetWorld();
		if (world)
			m_fLastShockWorldTime = world.GetWorldTime();
		m_iShockCount++;
		m_bShockOnCooldown = true;
		Replication.BumpMe();

		float cooldownMs = MED82_Settings.m_fShockCooldownSeconds * 1000.0;

		if (GetGame())
		{
			ScriptCallQueue callQueue = GetGame().GetCallqueue();
			if (callQueue)
			{
				callQueue.Remove(OnShockCooldownExpired);
				callQueue.CallLater(OnShockCooldownExpired, Math.Round(cooldownMs), false);
			}
		}

		if (!inArrest)
		{
			m_bRhythmDetermined = true;
			SetRhythmInternal(MED82_ECardiacRhythm.VF);
			vitals.SetVitalStateID(ACE_Medical_EVitalStateID.CARDIAC_ARREST);
			CancelAEDCharging();
			Rpc(RpcDo_PlayAEDShockSound);
			PlayAED3DSoundLocal("SOUND_MED82_AED_SHOCK");
			return MED82_EShockResult.INDUCED_VF;
		}

		float roscChance = ComputeROSCChance(baseRoscChance);
		if (Math.RandomFloat(0.0, 1.0) < roscChance)
		{
			TriggerROSC(vitals);
			CancelAEDCharging();
			Rpc(RpcDo_PlayAEDShockSound);
			PlayAED3DSoundLocal("SOUND_MED82_AED_SHOCK");
			return MED82_EShockResult.ROSC;
		}

		CancelAEDCharging();
		Rpc(RpcDo_PlayAEDShockSound);
		PlayAED3DSoundLocal("SOUND_MED82_AED_SHOCK");
		return MED82_EShockResult.SHOCK_NO_ROSC;
	}

	protected void OnShockCooldownExpired()
	{
		if (!Replication.IsServer())
			return;

		m_bShockOnCooldown = false;
		Replication.BumpMe();
	}

	protected float ComputeROSCChance(float baseChance)
	{
		float chance = baseChance;
		chance += 0.05 * m_iArrestEpiDoses;

		if (m_bAmiodaroneActive)
			chance += 0.20;

		if (m_fLidocaineBoost > 0.0)
			chance += m_fLidocaineBoost;

		return Math.Clamp(chance, 0.05, 0.95);
	}

	protected void TriggerROSC(notnull ACE_Medical_VitalsComponent vitals)
	{
		vitals.OnRevived();

		ACE_Medical_Circulation_Settings circSettings = ACE_SettingsHelperT<ACE_Medical_Circulation_Settings>.GetModSettings();
		if (circSettings)
			vitals.SetHeartRate(circSettings.m_CriticalThresholds.m_fHeartRateLowBPM);
		else
			vitals.SetHeartRate(60.0);

		vitals.SetVitalStateID(ACE_Medical_EVitalStateID.CRITICAL);

		ChimeraCharacter ownerChar = ChimeraCharacter.Cast(GetOwner());
		if (ownerChar)
		{
			SCR_CharacterDamageManagerComponent damageMgr = SCR_CharacterDamageManagerComponent.Cast(ownerChar.GetDamageManager());
			if (damageMgr)
				damageMgr.RegenVirtualHitZone(damageMgr.ACE_Medical_GetBrainHitZone());
		}

		ClearArrestTracking();
		SetRhythmInternal(MED82_ECardiacRhythm.SINUS);
	}

	protected MED82_ECardiacRhythm RollInitialArrestRhythm()
	{
		if (HasFatalBloodLoss())
		{
			if (Math.RandomFloat(0.0, 1.0) < 0.95)
				return MED82_ECardiacRhythm.ASYSTOLE;
			return MED82_ECardiacRhythm.VF;
		}

		if (Math.RandomFloat(0.0, 1.0) < 0.65)
			return MED82_ECardiacRhythm.VF;
		return MED82_ECardiacRhythm.VT;
	}

	protected bool HasFatalBloodLoss()
	{
		ChimeraCharacter ownerChar = ChimeraCharacter.Cast(GetOwner());
		if (!ownerChar)
			return false;

		SCR_CharacterDamageManagerComponent damageMgr = SCR_CharacterDamageManagerComponent.Cast(ownerChar.GetDamageManager());
		if (!damageMgr)
			return false;

		SCR_CharacterBloodHitZone bloodHZ = damageMgr.GetBloodHitZone();
		if (!bloodHZ)
			return false;

		if (bloodHZ.GetDamageState() == ACE_Medical_EBloodState.FATAL)
			return true;

		return bloodHZ.GetHealthScaled() <= bloodHZ.GetDamageStateThreshold(ACE_Medical_EBloodState.FATAL);
	}

	protected void ClearArrestTracking()
	{
		m_bRhythmDetermined = false;
		m_iArrestEpiDoses = 0;
		m_bAmiodaroneActive = false;
		m_fLidocaineBoost = 0.0;
		m_iCPRRoundsCompleted = 0;
	}

	protected void SetRhythmInternal(MED82_ECardiacRhythm newRhythm)
	{
		if (m_eRhythm == newRhythm)
			return;

		m_eRhythm = newRhythm;
		Replication.BumpMe();
	}

	void ResetCardiacState()
	{
		if (!Replication.IsServer())
			return;

		bool hadPads = m_bAEDPadsAttached || m_bAEDDeployedOnly;
		m_eRhythm = MED82_ECardiacRhythm.SINUS;
		m_bAEDPadsAttached = false;
		m_bAEDDeployedOnly = false;
		m_fLastShockWorldTime = -999999.0;
		m_bShockOnCooldown = false;
		CancelAEDCharging();
		ReleaseBoundAED();
		if (GetGame())
		{
			ScriptCallQueue callQueue = GetGame().GetCallqueue();
			if (callQueue)
				callQueue.Remove(OnShockCooldownExpired);
		}

		m_iShockCount = 0;
		m_bGMInducedArrest = false;
		ClearArrestTracking();
		Replication.BumpMe();
		if (hadPads)
		{
			Rpc(RpcDo_SyncAEDPadsAttached, false);
			SyncAEDPadsVisual();
		}
	}

	static ENotification RhythmToNotification(MED82_ECardiacRhythm rhythm)
	{
		switch (rhythm)
		{
			case MED82_ECardiacRhythm.SINUS:
				return ENotification.MED82_RHYTHM_SINUS;
			case MED82_ECardiacRhythm.SINUS_BRADYCARDIA:
				return ENotification.MED82_RHYTHM_BRADYCARDIA;
			case MED82_ECardiacRhythm.SINUS_TACHYCARDIA:
				return ENotification.MED82_RHYTHM_TACHYCARDIA;
			case MED82_ECardiacRhythm.VF:
				return ENotification.MED82_RHYTHM_VF;
			case MED82_ECardiacRhythm.VT:
				return ENotification.MED82_RHYTHM_VT;
			case MED82_ECardiacRhythm.PEA:
				return ENotification.MED82_RHYTHM_PEA;
			case MED82_ECardiacRhythm.ASYSTOLE:
				return ENotification.MED82_RHYTHM_ASYSTOLE;
		}
		return ENotification.MED82_RHYTHM_SINUS;
	}


	protected bool m_bGMInducedArrest = false;

	bool MED82_IsGMInducedArrest()
	{
		return m_bGMInducedArrest;
	}

	void MED82_ClearGMInducedArrest()
	{
		m_bGMInducedArrest = false;
	}

	bool ForceCardiacArrestRhythmServer(MED82_ECardiacRhythm arrestRhythm)
	{
		if (!Replication.IsServer())
			return false;

		if (!IsArrestRhythm(arrestRhythm))
			return false;

		if (arrestRhythm == MED82_ECardiacRhythm.PEA)
			arrestRhythm = MED82_ECardiacRhythm.ASYSTOLE;

		SCR_ChimeraCharacter ownerChar = SCR_ChimeraCharacter.Cast(GetOwner());
		if (!ownerChar)
			return false;

		CharacterControllerComponent charCtrl = ownerChar.GetCharacterController();
		if (!charCtrl || charCtrl.GetLifeState() == ECharacterLifeState.DEAD)
			return false;

		m_bGMInducedArrest = true;

		m_bRhythmDetermined = true;
		SetRhythmInternal(arrestRhythm);

		ACE_Medical_VitalStatesSystem vitalStatesSys = ACE_Medical_VitalStatesSystem.GetInstance(ownerChar.GetWorld());
		if (vitalStatesSys)
			vitalStatesSys.Register(ownerChar);

		ACE_Medical_VitalsComponent vitals = ACE_Medical_VitalsComponent.Cast(ownerChar.FindComponent(ACE_Medical_VitalsComponent));
		if (vitals)
		{
			vitals.SetVitalStateID(ACE_Medical_EVitalStateID.CARDIAC_ARREST);
			vitals.SetHeartRate(0.0);
			vitals.SetCardiacOutput(0.0);
			vitals.SetMeanArterialPressure(0.0);
			vitals.SetPulsePressure(0.0);
		}

		SCR_CharacterDamageManagerComponent damageMgr = SCR_CharacterDamageManagerComponent.Cast(ownerChar.GetDamageManager());
		if (damageMgr)
		{
			SCR_CharacterResilienceHitZone resilienceHZ = damageMgr.GetResilienceHitZone();
			if (resilienceHZ)
				resilienceHZ.SetHealthScaled(0.0);

			damageMgr.UpdateConsciousness();
		}

		return true;
	}

	override bool RplSave(ScriptBitWriter writer)
	{
		writer.WriteInt(m_eRhythm);
		writer.WriteBool(m_bAEDPadsAttached);
		writer.WriteBool(m_bAEDDeployedOnly);
		writer.WriteBool(m_bShockOnCooldown);
		writer.WriteInt(m_iShockCount);
		return true;
	}

	override bool RplLoad(ScriptBitReader reader)
	{
		int rhythmInt;
		reader.ReadInt(rhythmInt);
		m_eRhythm = rhythmInt;
		reader.ReadBool(m_bAEDPadsAttached);
		reader.ReadBool(m_bAEDDeployedOnly);
		SyncAEDPadsVisual();
		if (m_bAEDPadsAttached && GetGame())
		{
			ScriptCallQueue callQueue = GetGame().GetCallqueue();
			if (callQueue)
			{
				callQueue.Remove(UpdateAEDPadsVisualOffset);
				callQueue.CallLater(UpdateAEDPadsVisualOffset, 500, false);
			}
		}
		reader.ReadBool(m_bShockOnCooldown);
		reader.ReadInt(m_iShockCount);
		return true;
	}
}
