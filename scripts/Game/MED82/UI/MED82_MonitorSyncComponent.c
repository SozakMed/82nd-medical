// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU GPL v2 or later; see LICENSE.
// ABSOLUTELY NO WARRANTY; see LICENSE for details.

sealed class MED82_ConsumableTypePredicate : InventorySearchPredicate
{
	SCR_EConsumableType m_eTargetType;
	SCR_EConsumableType m_eAltType;
	bool m_bHasAltType;

	void MED82_ConsumableTypePredicate(SCR_EConsumableType targetType, bool hasAlt = false, SCR_EConsumableType altType = SCR_EConsumableType.NONE)
	{
		m_eTargetType = targetType;
		m_bHasAltType = hasAlt;
		m_eAltType = altType;
		QueryComponentTypes.Insert(SCR_ConsumableItemComponent);
	}

	override protected bool IsMatch(BaseInventoryStorageComponent storage, IEntity item, array<GenericComponent> queriedComponents, array<BaseItemAttributeData> queriedAttributes)
	{
		if (!queriedComponents || queriedComponents.IsEmpty())
			return false;

		SCR_ConsumableItemComponent consumable = SCR_ConsumableItemComponent.Cast(queriedComponents[0]);
		if (!consumable)
			return false;

		SCR_EConsumableType itemType = consumable.GetConsumableType();
		if (itemType == m_eTargetType)
			return true;

		if (m_bHasAltType && itemType == m_eAltType)
			return true;

		return false;
	}
}

sealed class MED82_MonitorSyncComponentClass : ScriptComponentClass
{
}

sealed class MED82_MonitorSyncComponent : ScriptComponent
{
	protected static const int POLL_INTERVAL_MS = 1000;
	protected static const float MAX_MONITOR_DISTANCE_SQ = 100.0;
	protected static const float MAX_TREATMENT_DISTANCE_SQ = 12.25;
	protected static const float MIN_CONSUMABLE_FALLBACK_DELAY_MS = 1500.0;
	protected static const float MENU_RPC_COOLDOWN_MS = 250.0;
	protected static const float DEFAULT_BASE_FLOW_ML_PER_SEC = 12.5;
	protected static const float DAMAGED_HEALTH_THRESHOLD = 0.99;

	protected static const int PACK_BLOOD_SHIFT = 8;
	protected static const int PACK_PAIN_SHIFT = 16;
	protected static const int PACK_PCT_MASK = 127;

	protected RplId m_SubscribedPatientId = RplId.Invalid();
	protected string m_sLastSentTreatmentLog = "";
	protected bool m_bServerPollingActive = false;

	protected int m_iLocalSubscriptionCount = 0;
	protected RplId m_LocalTargetId = RplId.Invalid();
	protected ref MED82_MonitorSnapshot m_LatestSnapshot = new MED82_MonitorSnapshot();
	protected ref ScriptInvoker m_OnSnapshotUpdated = new ScriptInvoker();

	protected static const int EQUIP_POLL_MS = 50;
	protected static const int MAX_EQUIP_RETRIES = 80;

	protected RplId m_PendingPatientId = RplId.Invalid();
	protected RplId m_PendingItemId = RplId.Invalid();
	protected int m_iPendingActionType = -1;
	protected ECharacterHitZoneGroup m_ePendingBodyPart = ECharacterHitZoneGroup.VIRTUAL;
	protected int m_iPendingAuthorId = 0;
	protected SCR_CharacterControllerComponent m_PendingMedicCtrl;
	protected float m_fPendingStartWorldTime;
	protected float m_fLastSubscribeRpcTime;
	protected float m_fLastMenuActionRpcTime;

	protected MED82_TimedAnimationHelperCompartment m_pActiveTimedHelper;
	protected RplId m_TimedPatientId = RplId.Invalid();
	protected RplId m_TimedItemId = RplId.Invalid();
	protected int m_iTimedActionType = -1;
	protected ECharacterHitZoneGroup m_eTimedBodyPart = ECharacterHitZoneGroup.VIRTUAL;
	protected int m_iTimedAuthorId = 0;

	protected RplId m_LocalAnimPatientId = RplId.Invalid();
	protected RplId m_LocalAnimItemId = RplId.Invalid();
	protected ECharacterHitZoneGroup m_eLocalAnimBodyPart = ECharacterHitZoneGroup.VIRTUAL;
	protected int m_iLocalEquipRetries = 0;
	protected bool m_bLocalEquipRequested = false;
	protected bool m_bLocalAnimIsAEDBandage = false;

	protected static RplId GetEntityRplId(IEntity entity)
	{
		if (!entity)
			return RplId.Invalid();

		RplComponent rpl = RplComponent.Cast(entity.FindComponent(RplComponent));
		if (rpl)
			return rpl.Id();

		return Replication.FindItemId(entity);
	}

	protected static IEntity FindEntityByRplId(RplId rplId)
	{
		if (!rplId.IsValid())
			return null;

		Managed item = Replication.FindItem(rplId);
		RplComponent rpl = RplComponent.Cast(item);
		if (rpl)
			return rpl.GetEntity();

		return IEntity.Cast(item);
	}

	protected static float GetServerWorldTimeMs()
	{
		if (!GetGame())
			return 0.0;

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return 0.0;

		return world.GetWorldTime();
	}

	protected static bool IsRpcOnCooldown(float nowMs, float lastMs)
	{
		if (lastMs <= 0.0 || nowMs < lastMs)
			return false;

		return nowMs - lastMs < MENU_RPC_COOLDOWN_MS;
	}

	protected static bool IsValidBodyPartGroup(int bodyPartGroup)
	{
		return bodyPartGroup == ECharacterHitZoneGroup.VIRTUAL
			|| bodyPartGroup == ECharacterHitZoneGroup.HEAD
			|| bodyPartGroup == ECharacterHitZoneGroup.UPPERTORSO
			|| bodyPartGroup == ECharacterHitZoneGroup.LOWERTORSO
			|| bodyPartGroup == ECharacterHitZoneGroup.LEFTARM
			|| bodyPartGroup == ECharacterHitZoneGroup.RIGHTARM
			|| bodyPartGroup == ECharacterHitZoneGroup.LEFTLEG
			|| bodyPartGroup == ECharacterHitZoneGroup.RIGHTLEG;
	}

	protected static bool IsItemPossessedByMedic(IEntity item, IEntity medic)
	{
		if (!item || !medic || item.IsDeleted())
			return false;

		if (item.GetRootParent() == medic)
			return true;

		InventoryItemComponent itemComp = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
		if (!itemComp)
			return false;

		InventoryStorageSlot parentSlot = itemComp.GetParentSlot();
		if (!parentSlot)
			return false;

		BaseInventoryStorageComponent storage = parentSlot.GetStorage();
		if (!storage)
			return false;

		InventoryStorageManagerComponent storageMgr = storage.GetHierarchyManager();
		return storageMgr && storageMgr.GetOwner() == medic;
	}

	static MED82_MonitorSyncComponent GetLocalInstance()
	{
		PlayerController pc = GetGame().GetPlayerController();
		if (!pc)
			return null;

		return MED82_MonitorSyncComponent.Cast(pc.FindComponent(MED82_MonitorSyncComponent));
	}

	ScriptInvoker GetOnSnapshotUpdated()
	{
		return m_OnSnapshotUpdated;
	}

	MED82_MonitorSnapshot GetLatestSnapshot()
	{
		return m_LatestSnapshot;
	}

	static int CountConsumableInInventory(IEntity holder, SCR_EConsumableType targetType, bool hasAlt = false, SCR_EConsumableType altType = SCR_EConsumableType.NONE)
	{
		if (!holder)
			return 0;

		SCR_InventoryStorageManagerComponent invMgr = SCR_InventoryStorageManagerComponent.Cast(holder.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!invMgr)
			return 0;

		array<IEntity> matches = {};
		MED82_ConsumableTypePredicate predicate = new MED82_ConsumableTypePredicate(targetType, hasAlt, altType);
		invMgr.FindItems(matches, predicate);
		return matches.Count();
	}

	static IEntity FindConsumableInInventory(IEntity holder, SCR_EConsumableType targetType, bool hasAlt = false, SCR_EConsumableType altType = SCR_EConsumableType.NONE)
	{
		if (!holder)
			return null;

		SCR_InventoryStorageManagerComponent invMgr = SCR_InventoryStorageManagerComponent.Cast(holder.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!invMgr)
			return null;

		MED82_ConsumableTypePredicate predicate = new MED82_ConsumableTypePredicate(targetType, hasAlt, altType);
		return invMgr.FindItem(predicate);
	}

	void SubscribePatient(SCR_ChimeraCharacter patient)
	{
		if (!patient)
			return;

		RplId patientId = Replication.FindItemId(patient);
		if (!patientId.IsValid())
			return;

		m_iLocalSubscriptionCount++;
		m_LatestSnapshot.m_bOutOfRange = false;

		if (m_LocalTargetId != patientId)
		{
			m_LocalTargetId = patientId;
			m_LatestSnapshot = new MED82_MonitorSnapshot();
			m_LatestSnapshot.m_PatientId = patientId;
			Rpc(RpcAsk_SubscribeMonitor, patientId);
		}
		else if (m_iLocalSubscriptionCount == 1)
		{
			Rpc(RpcAsk_SubscribeMonitor, patientId);
		}
	}

	void UnsubscribePatient()
	{
		if (m_iLocalSubscriptionCount > 0)
			m_iLocalSubscriptionCount--;

		if (m_iLocalSubscriptionCount == 0 && m_LocalTargetId.IsValid())
		{
			m_LocalTargetId = RplId.Invalid();
			Rpc(RpcAsk_UnsubscribeMonitor);
		}
	}

	void RequestMenuAction(SCR_ChimeraCharacter patient, MED82_EMenuActionType actionType, ECharacterHitZoneGroup bodyPart)
	{
		if (!patient)
			return;

		RplId patientId = Replication.FindItemId(patient);
		if (!patientId.IsValid())
			return;

		Rpc(RpcAsk_PerformMenuAction, patientId, actionType, bodyPart);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_SubscribeMonitor(RplId patientId)
	{
		if (!Replication.IsServer())
			return;

		float nowMs = GetServerWorldTimeMs();
		if (IsRpcOnCooldown(nowMs, m_fLastSubscribeRpcTime))
			return;
		m_fLastSubscribeRpcTime = nowMs;

		m_SubscribedPatientId = patientId;
		m_sLastSentTreatmentLog = "";

		if (!m_bServerPollingActive)
		{
			ScriptCallQueue callQueue = null;
			if (GetGame())
				callQueue = GetGame().GetCallqueue();
			if (callQueue)
			{
				m_bServerPollingActive = true;
				callQueue.CallLater(ServerPushSnapshotTick, POLL_INTERVAL_MS, true);
			}
		}

		ServerPushSnapshotTick();
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_UnsubscribeMonitor()
	{
		if (!Replication.IsServer())
			return;

		StopServerPolling();
	}

	protected void StopServerPolling()
	{
		m_SubscribedPatientId = RplId.Invalid();
		m_sLastSentTreatmentLog = "";

		if (m_bServerPollingActive)
		{
			m_bServerPollingActive = false;
			ScriptCallQueue callQueue = null;
			if (GetGame())
				callQueue = GetGame().GetCallqueue();
			if (callQueue)
				callQueue.Remove(ServerPushSnapshotTick);
		}
	}

	protected void ServerPushSnapshotTick()
	{
		if (!Replication.IsServer() || !m_SubscribedPatientId.IsValid())
		{
			StopServerPolling();
			return;
		}

		SCR_ChimeraCharacter patient = SCR_ChimeraCharacter.Cast(Replication.FindItem(m_SubscribedPatientId));
		if (!patient)
		{
			StopServerPolling();
			return;
		}

		SCR_PlayerController ownerPC = SCR_PlayerController.Cast(GetOwner());
		if (!ownerPC)
		{
			StopServerPolling();
			return;
		}

		SCR_EditorManagerCore editorCore = SCR_EditorManagerCore.Cast(SCR_EditorManagerCore.GetInstance(SCR_EditorManagerCore));
		SCR_EditorManagerEntity editorMgr;
		if (editorCore)
			editorMgr = editorCore.GetEditorManager(ownerPC.GetPlayerId());
		bool isGMOpen = editorMgr && editorMgr.IsOpened();

		IEntity medicEntity = ownerPC.GetControlledEntity();
		if (!medicEntity)
		{
			if (!isGMOpen)
			{
				StopServerPolling();
				return;
			}
		}
		else if (medicEntity != patient)
		{
			if (!isGMOpen && vector.DistanceSq(medicEntity.GetOrigin(), patient.GetOrigin()) > MAX_MONITOR_DISTANCE_SQ)
			{
				Rpc(RpcDo_NotifyRangeDisconnect, m_SubscribedPatientId);
				StopServerPolling();
				return;
			}
		}

		ACE_Medical_VitalsComponent vitals = ACE_Medical_VitalsComponent.Cast(patient.FindComponent(ACE_Medical_VitalsComponent));
		float hr = 0.0;
		float systolic = 0.0;
		float diastolic = 0.0;
		float spo2 = 0.0;
		float rr = 0.0;
		float etco2 = 0.0;
		int vitalState = ACE_Medical_EVitalStateID.STABLE;
		int statusFlags = 0;

		if (vitals)
		{
			hr = vitals.GetHeartRate();

			Tuple2<float, float> pressures = vitals.GetBloodPressures();
			if (pressures)
			{
				systolic = pressures.param2 * ACE_PhysicalConstants.KPA2MMHG;
				diastolic = pressures.param1 * ACE_PhysicalConstants.KPA2MMHG;
			}

			spo2 = vitals.GetSpO2();
			rr = vitals.GetRespiratoryRate();
			etco2 = vitals.GetPalvCO2() * ACE_PhysicalConstants.KPA2MMHG;

			vitalState = vitals.GetVitalStateID();

			if (vitals.HasTensionPneumothorax())
				statusFlags |= MED82_MonitorSnapshot.FLAG_TENSION_PNEUMO;
			if (vitals.IsCPRPerformed())
				statusFlags |= MED82_MonitorSnapshot.FLAG_CPR_ACTIVE;
		}

		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(patient.FindComponent(MED82_CardiacComponent));
		if (cardiacComp)
		{
			if (cardiacComp.AreAEDPadsAttached())
				statusFlags |= MED82_MonitorSnapshot.FLAG_AED_PADS_ATTACHED;
			if (cardiacComp.IsAEDCharging())
				statusFlags |= MED82_MonitorSnapshot.FLAG_AED_CHARGING;
			if (cardiacComp.IsAEDCharged())
				statusFlags |= MED82_MonitorSnapshot.FLAG_AED_CHARGED;
			if (cardiacComp.IsAEDDeployedOnly())
				statusFlags |= MED82_MonitorSnapshot.FLAG_AED_DEPLOYING;
			if (!cardiacComp.AreAEDPadsAttached() && !cardiacComp.IsAEDDeployedOnly() && medicEntity)
			{
				if (MED82_AEDComponent.HasAEDInInventory(medicEntity) && !MED82_AEDComponent.HasAvailableAEDInInventory(medicEntity, m_SubscribedPatientId))
					statusFlags |= MED82_MonitorSnapshot.FLAG_AED_IN_USE_ELSEWHERE;
			}
		}

		int rhythm = DeriveCardiacRhythm(patient, vitalState, hr);

		int accessMask = 0;
		float flowMult = 0.0;
		float flowMLPerMin = 0.0;
		MED82_AccessComponent accessComp = MED82_AccessComponent.Cast(patient.FindComponent(MED82_AccessComponent));
		if (accessComp)
		{
			accessMask = accessComp.GetAccessBitmask();
			flowMult = accessComp.GetTotalFlowRateMultiplier();

			float baseFlowMLPerSec = MED82_Settings.m_fBaseInfusionFlowMLPerSec;

			flowMLPerMin = baseFlowMLPerSec * flowMult * 60.0;

			if (accessComp.HasIVAccess() && (vitalState == ACE_Medical_EVitalStateID.CARDIAC_ARREST || vitalState == ACE_Medical_EVitalStateID.RESUSCITATION))
				statusFlags |= MED82_MonitorSnapshot.FLAG_IV_PAUSED_ARREST;
		}

		float activeInfusionML = 0.0;
		MED82_BloodComponent bloodComp = MED82_BloodComponent.Cast(patient.FindComponent(MED82_BloodComponent));
		if (bloodComp)
			activeInfusionML = bloodComp.GetActiveInfusionVolumeML();

		int tourniquetMask = 0;
		int bleedingMask = 0;
		int damagedMask = 0;
		GatherInjuryMasks(patient, tourniquetMask, bleedingMask, damagedMask);

		int bloodPct = 100;
		int painPct = 0;
		SCR_CharacterDamageManagerComponent dmgMgr = SCR_CharacterDamageManagerComponent.Cast(patient.GetDamageManager());
		if (dmgMgr)
		{
			SCR_CharacterBloodHitZone bloodHZ = dmgMgr.GetBloodHitZone();
			if (bloodHZ)
				bloodPct = Math.ClampInt(Math.Round(bloodHZ.GetHealthScaled() * 100.0), 0, 100);

			ACE_Medical_PainHitZone painHZ = dmgMgr.ACE_Medical_GetPainHitZone();
			if (painHZ)
			{
				float effectivePainHealth = Math.Clamp(painHZ.GetHealthScaled() + dmgMgr.ACE_Medical_GetPainSuppression(), 0.0, 1.0);
				painPct = Math.ClampInt(Math.Round((1.0 - effectivePainHealth) * 100.0), 0, 100);
			}
		}

		int packedStatus = statusFlags | (bloodPct << PACK_BLOOD_SHIFT) | (painPct << PACK_PAIN_SHIFT);

		Rpc(
			RpcDo_ReceiveMonitorVitals,
			m_SubscribedPatientId,
			hr,
			systolic,
			diastolic,
			spo2,
			rr,
			etco2
		);

		Rpc(
			RpcDo_ReceiveMonitorFlow,
			m_SubscribedPatientId,
			flowMult,
			flowMLPerMin,
			activeInfusionML,
			damagedMask
		);

		Rpc(
			RpcDo_ReceiveMonitorStatus,
			m_SubscribedPatientId,
			vitalState,
			rhythm,
			accessMask,
			tourniquetMask,
			bleedingMask,
			packedStatus
		);

		string logText = "";
		ACE_Medical_MedicationComponent medComp = ACE_Medical_MedicationComponent.Cast(patient.FindComponent(ACE_Medical_MedicationComponent));
		if (medComp)
			logText = BuildLogChangeMarker(medComp);

		if (logText != m_sLastSentTreatmentLog)
		{
			m_sLastSentTreatmentLog = logText;
			Rpc(RpcDo_ReceiveTreatmentLog, m_SubscribedPatientId, logText);
		}
	}

	protected int DeriveCardiacRhythm(notnull SCR_ChimeraCharacter patient, int vitalState, float hr)
	{
		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(patient.FindComponent(MED82_CardiacComponent));
		if (cardiacComp)
		{
			cardiacComp.UpdateRhythmFromVitals();
			return cardiacComp.GetRhythm();
		}

		if (vitalState == ACE_Medical_EVitalStateID.CARDIAC_ARREST)
		{
			if (hr <= 5.0)
				return MED82_ECardiacRhythm.ASYSTOLE;

			if (hr >= 150.0)
				return MED82_ECardiacRhythm.VF;

			return MED82_ECardiacRhythm.ASYSTOLE;
		}

		if (hr >= 165.0)
			return MED82_ECardiacRhythm.VT;
		if (hr > 100.0)
			return MED82_ECardiacRhythm.SINUS_TACHYCARDIA;
		if (hr > 0.0 && hr < 60.0)
			return MED82_ECardiacRhythm.SINUS_BRADYCARDIA;

		return MED82_ECardiacRhythm.SINUS;
	}

	protected void GatherInjuryMasks(notnull SCR_ChimeraCharacter patient, out int tourniquetMask, out int bleedingMask, out int damagedMask)
	{
		tourniquetMask = 0;
		bleedingMask = 0;
		damagedMask = 0;

		SCR_CharacterDamageManagerComponent dmgMgr = SCR_CharacterDamageManagerComponent.Cast(patient.GetDamageManager());
		if (!dmgMgr)
			return;

		if (dmgMgr.GetGroupTourniquetted(ECharacterHitZoneGroup.LEFTARM))
			tourniquetMask |= MED82_ETourniquetBit.LEFT_ARM;
		if (dmgMgr.GetGroupTourniquetted(ECharacterHitZoneGroup.RIGHTARM))
			tourniquetMask |= MED82_ETourniquetBit.RIGHT_ARM;
		if (dmgMgr.GetGroupTourniquetted(ECharacterHitZoneGroup.LEFTLEG))
			tourniquetMask |= MED82_ETourniquetBit.LEFT_LEG;
		if (dmgMgr.GetGroupTourniquetted(ECharacterHitZoneGroup.RIGHTLEG))
			tourniquetMask |= MED82_ETourniquetBit.RIGHT_LEG;

		array<ref SCR_PersistentDamageEffect> bleedingEffects = {};
		dmgMgr.FindAllDamageEffectsOfType(SCR_BleedingDamageEffect, bleedingEffects);
		foreach (SCR_PersistentDamageEffect effect : bleedingEffects)
		{
			SCR_BleedingDamageEffect bleedingEffect = SCR_BleedingDamageEffect.Cast(effect);
			if (!bleedingEffect || bleedingEffect.GetDPS() <= 0)
				continue;

			HitZone affectedHZ = bleedingEffect.GetAffectedHitZone();
			if (!affectedHZ)
				continue;

			SCR_CharacterHitZone affectedCharHZ = SCR_CharacterHitZone.Cast(affectedHZ);
			if (affectedCharHZ && dmgMgr.GetGroupTourniquetted(affectedCharHZ.GetHitZoneGroup()))
				continue;

			MED82_EBleedingBit regionBit = MED82_MonitorSnapshot.HitZoneToRegionBit(affectedHZ);
			if (regionBit == 0 && affectedCharHZ)
				regionBit = MED82_MonitorSnapshot.GroupToRegionBit(affectedCharHZ.GetHitZoneGroup());

			bleedingMask |= regionBit;
		}

		MED82_SurgeryComponent surgeryComp = MED82_SurgeryComponent.Cast(patient.FindComponent(MED82_SurgeryComponent));
		if (surgeryComp && surgeryComp.HasSevereInjury())
			bleedingMask |= MED82_EBleedingBit.CHEST;

		if (dmgMgr.GetGroupHealthScaled(ECharacterHitZoneGroup.HEAD) < DAMAGED_HEALTH_THRESHOLD)
			damagedMask |= MED82_EBleedingBit.HEAD;
		if (dmgMgr.GetGroupHealthScaled(ECharacterHitZoneGroup.UPPERTORSO) < DAMAGED_HEALTH_THRESHOLD
			|| dmgMgr.GetGroupHealthScaled(ECharacterHitZoneGroup.LOWERTORSO) < DAMAGED_HEALTH_THRESHOLD)
			damagedMask |= MED82_EBleedingBit.CHEST;
		if (dmgMgr.GetGroupHealthScaled(ECharacterHitZoneGroup.LEFTARM) < DAMAGED_HEALTH_THRESHOLD)
			damagedMask |= MED82_EBleedingBit.LEFT_ARM;
		if (dmgMgr.GetGroupHealthScaled(ECharacterHitZoneGroup.RIGHTARM) < DAMAGED_HEALTH_THRESHOLD)
			damagedMask |= MED82_EBleedingBit.RIGHT_ARM;
		if (dmgMgr.GetGroupHealthScaled(ECharacterHitZoneGroup.LEFTLEG) < DAMAGED_HEALTH_THRESHOLD)
			damagedMask |= MED82_EBleedingBit.LEFT_LEG;
		if (dmgMgr.GetGroupHealthScaled(ECharacterHitZoneGroup.RIGHTLEG) < DAMAGED_HEALTH_THRESHOLD)
			damagedMask |= MED82_EBleedingBit.RIGHT_LEG;

		array<HitZone> hitZones = {};
		dmgMgr.GetAllHitZones(hitZones);
		foreach (HitZone hitZone : hitZones)
		{
			if (!hitZone)
				continue;

			MED82_EBleedingBit regionBit = MED82_MonitorSnapshot.HitZoneToRegionBit(hitZone);
			if (regionBit == 0)
				continue;

			SCR_CharacterHitZone charHZ = SCR_CharacterHitZone.Cast(hitZone);
			if (charHZ.GetHealthScaled() < DAMAGED_HEALTH_THRESHOLD)
				damagedMask |= regionBit;
		}
	}

	protected string BuildLogChangeMarker(notnull ACE_Medical_MedicationComponent medComp)
	{
		array<float> times;
		array<string> messages;
		array<string> authors;
		medComp.GetLogData(times, messages, authors);
		if (!messages || messages.IsEmpty())
			return "";

		string marker = messages.Count().ToString();
		if (times && !times.IsEmpty())
			marker = marker + "@" + times[times.Count() - 1].ToString();

		return marker + ":" + messages[messages.Count() - 1];
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_ReceiveMonitorVitals(
		RplId patientId,
		float hr,
		float systolic,
		float diastolic,
		float spo2,
		float rr,
		float etco2
	)
	{
		if (patientId != m_LocalTargetId)
			return;

		m_LatestSnapshot.m_PatientId = patientId;
		m_LatestSnapshot.m_fHeartRate = hr;
		m_LatestSnapshot.m_fSystolicBP = systolic;
		m_LatestSnapshot.m_fDiastolicBP = diastolic;
		m_LatestSnapshot.m_fSpO2 = spo2;
		m_LatestSnapshot.m_fRespiratoryRate = rr;
		m_LatestSnapshot.m_fEtCO2 = etco2;
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_ReceiveMonitorFlow(
		RplId patientId,
		float flowMult,
		float flowMLPerMin,
		float activeInfusionML,
		int damagedMask
	)
	{
		if (patientId != m_LocalTargetId)
			return;

		m_LatestSnapshot.m_PatientId = patientId;
		m_LatestSnapshot.m_iDamagedMask = damagedMask;
		m_LatestSnapshot.m_fFlowRateMultiplier = flowMult;
		m_LatestSnapshot.m_fFlowRateMLPerMin = flowMLPerMin;
		m_LatestSnapshot.m_fActiveInfusionML = activeInfusionML;
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_ReceiveMonitorStatus(
		RplId patientId,
		int vitalState,
		int rhythm,
		int accessMask,
		int tourniquetMask,
		int bleedingMask,
		int packedStatus
	)
	{
		if (patientId != m_LocalTargetId)
			return;

		m_LatestSnapshot.m_PatientId = patientId;
		m_LatestSnapshot.m_eVitalState = vitalState;
		m_LatestSnapshot.m_iCardiacRhythm = rhythm;
		m_LatestSnapshot.m_iAccessMask = accessMask;
		m_LatestSnapshot.m_iTourniquetMask = tourniquetMask;
		m_LatestSnapshot.m_iBleedingMask = bleedingMask;
		m_LatestSnapshot.m_iStatusFlags = packedStatus & 255;
		m_LatestSnapshot.m_iBloodVolumePct = (packedStatus >> PACK_BLOOD_SHIFT) & PACK_PCT_MASK;
		m_LatestSnapshot.m_iPainPct = (packedStatus >> PACK_PAIN_SHIFT) & PACK_PCT_MASK;
		m_LatestSnapshot.m_bOutOfRange = false;

		m_OnSnapshotUpdated.Invoke(m_LatestSnapshot);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_ReceiveTreatmentLog(RplId patientId, string logText)
	{
		if (patientId != m_LocalTargetId)
			return;

		m_LatestSnapshot.m_sTreatmentLog = logText;
		m_OnSnapshotUpdated.Invoke(m_LatestSnapshot);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_NotifyRangeDisconnect(RplId patientId)
	{
		if (patientId != m_LocalTargetId)
			return;

		m_LatestSnapshot.m_bOutOfRange = true;
		m_OnSnapshotUpdated.Invoke(m_LatestSnapshot);
	}

	protected bool IsConsumableMenuAction(int actionType)
	{
		switch (actionType)
		{
			case MED82_EMenuActionType.ESTABLISH_IV_16G:
			case MED82_EMenuActionType.ESTABLISH_IV_20G:
			case MED82_EMenuActionType.ESTABLISH_IO:
			case MED82_EMenuActionType.ADMIN_BLOOD_BAG:
			case MED82_EMenuActionType.ADMIN_PLASMA_BAG:
			case MED82_EMenuActionType.ADMIN_SALINE_BAG:
			case MED82_EMenuActionType.ADMIN_FENTANYL:
			case MED82_EMenuActionType.ADMIN_TXA:
			case MED82_EMenuActionType.ADMIN_AMIODARONE:
			case MED82_EMenuActionType.ADMIN_LIDOCAINE:
			case MED82_EMenuActionType.ADMIN_ONDANSETRON:
			case MED82_EMenuActionType.ADMIN_NOREPINEPHRINE:
			case MED82_EMenuActionType.ADMIN_MORPHINE:
			case MED82_EMenuActionType.ADMIN_EPINEPHRINE:
			case MED82_EMenuActionType.ADMIN_PHENYLEPHRINE:
			case MED82_EMenuActionType.ADMIN_METOPROLOL:
			case MED82_EMenuActionType.ADMIN_ATROPINE:
			case MED82_EMenuActionType.ADMIN_NALOXONE:
			case MED82_EMenuActionType.ADMIN_AMMONIUM_CARBONATE:
			case MED82_EMenuActionType.BANDAGE:
			case MED82_EMenuActionType.TOURNIQUET_APPLY:
			case MED82_EMenuActionType.SUTURE_SEVERE:
			case MED82_EMenuActionType.CHEST_SEAL:
			case MED82_EMenuActionType.NCD:
				return true;
		}

		return false;
	}

	protected IEntity FindConsumableForMenuAction(notnull IEntity medicEntity, int actionType)
	{
		switch (actionType)
		{
			case MED82_EMenuActionType.ESTABLISH_IV_16G:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.MED82_IV_16G);
			case MED82_EMenuActionType.ESTABLISH_IV_20G:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.MED82_IV_20G);
			case MED82_EMenuActionType.ESTABLISH_IO:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.MED82_IO_FAST1);
			case MED82_EMenuActionType.ADMIN_BLOOD_BAG:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.MED82_BLOOD_BAG);
			case MED82_EMenuActionType.ADMIN_PLASMA_BAG:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.MED82_PLASMA_BAG);
			case MED82_EMenuActionType.ADMIN_SALINE_BAG:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.SALINE);
			case MED82_EMenuActionType.ADMIN_FENTANYL:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.MED82_FENTANYL);
			case MED82_EMenuActionType.ADMIN_TXA:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.MED82_TXA);
			case MED82_EMenuActionType.ADMIN_AMIODARONE:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.MED82_AMIODARONE);
			case MED82_EMenuActionType.ADMIN_LIDOCAINE:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.MED82_LIDOCAINE);
			case MED82_EMenuActionType.ADMIN_ONDANSETRON:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.MED82_ONDANSETRON);
			case MED82_EMenuActionType.ADMIN_NOREPINEPHRINE:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.MED82_NOREPINEPHRINE);
			case MED82_EMenuActionType.ADMIN_MORPHINE:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.MORPHINE);
			case MED82_EMenuActionType.ADMIN_EPINEPHRINE:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.ACE_MEDICAL_EPINEPHRINE_INJECTOR, true, SCR_EConsumableType.ACE_MEDICAL_EPINEPHRINE);
			case MED82_EMenuActionType.ADMIN_PHENYLEPHRINE:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.ACE_MEDICAL_PHENYLEPHRINE_INJECTOR);
			case MED82_EMenuActionType.ADMIN_METOPROLOL:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.ACE_MEDICAL_METOPROLOL_INJECTOR);
			case MED82_EMenuActionType.ADMIN_ATROPINE:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.MED82_ATROPINE_AUTOINJECTOR);
			case MED82_EMenuActionType.ADMIN_NALOXONE:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.MED82_NALOXONE_NASAL_SPRAY, true, SCR_EConsumableType.ACE_MEDICAL_NALOXONE_INJECTOR);
			case MED82_EMenuActionType.ADMIN_AMMONIUM_CARBONATE:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.ACE_MEDICAL_AMMONIUM_CARBONATE);
			case MED82_EMenuActionType.BANDAGE:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.BANDAGE);
			case MED82_EMenuActionType.TOURNIQUET_APPLY:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.TOURNIQUET);
			case MED82_EMenuActionType.SUTURE_SEVERE:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.MED82_SURGICAL_KIT);
			case MED82_EMenuActionType.CHEST_SEAL:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.ACE_MEDICAL_CHEST_SEAL);
			case MED82_EMenuActionType.NCD:
				return FindConsumableInInventory(medicEntity, SCR_EConsumableType.ACE_MEDICAL_NCD_KIT);
		}

		return null;
	}

	protected bool CanStartConsumableActionServer(
		notnull SCR_ChimeraCharacter patient,
		notnull IEntity medicEntity,
		notnull IEntity item,
		int actionType,
		ECharacterHitZoneGroup bodyPartGroup
	)
	{
		SCR_ConsumableItemComponent consumableComp = SCR_ConsumableItemComponent.Cast(item.FindComponent(SCR_ConsumableItemComponent));
		if (!consumableComp)
			return false;

		SCR_ConsumableEffectBase effect = consumableComp.GetConsumableEffect();
		if (!effect)
			return false;

		MED82_AccessComponent accessComp = MED82_AccessComponent.Cast(patient.FindComponent(MED82_AccessComponent));
		MED82_EAccessSite site = MED82_AccessComponent.HitZoneGroupToAccessSite(bodyPartGroup);
		SCR_EConsumableFailReason failReason = SCR_EConsumableFailReason.NONE;

		switch (actionType)
		{
			case MED82_EMenuActionType.ESTABLISH_IV_16G:
				return accessComp && accessComp.CanEstablishAccess(site, MED82_EAccessType.IV_16G, failReason);

			case MED82_EMenuActionType.ESTABLISH_IV_20G:
				return accessComp && accessComp.CanEstablishAccess(site, MED82_EAccessType.IV_20G, failReason);

			case MED82_EMenuActionType.ESTABLISH_IO:
				return accessComp && accessComp.CanEstablishAccess(MED82_EAccessSite.STERNUM, MED82_EAccessType.IO_FAST1, failReason);

			case MED82_EMenuActionType.BANDAGE:
			{
				SCR_CharacterDamageManagerComponent dmgMgr = SCR_CharacterDamageManagerComponent.Cast(patient.GetDamageManager());
				MED82_EBleedingBit regionBit = MED82_MonitorSnapshot.GroupToRegionBit(bodyPartGroup);
				return dmgMgr && regionBit != 0 && IsRegionBleedingServer(dmgMgr, regionBit);
			}

			case MED82_EMenuActionType.TOURNIQUET_APPLY:
			{
				if (!IsLimbGroup(bodyPartGroup))
					return false;
				SCR_CharacterDamageManagerComponent dmgMgr = SCR_CharacterDamageManagerComponent.Cast(patient.GetDamageManager());
				return dmgMgr && !dmgMgr.GetGroupTourniquetted(bodyPartGroup);
			}

			case MED82_EMenuActionType.SUTURE_SEVERE:
			{
				MED82_SurgeryComponent surgery = MED82_SurgeryComponent.Cast(patient.FindComponent(MED82_SurgeryComponent));
				return surgery && surgery.HasSevereInjury();
			}

			case MED82_EMenuActionType.CHEST_SEAL:
			{
				ACE_Medical_VitalsComponent vitals = ACE_Medical_VitalsComponent.Cast(patient.FindComponent(ACE_Medical_VitalsComponent));
				return vitals && vitals.GetPneumothoraxScale() > 0 && effect.CanApplyEffect(patient, medicEntity, failReason);
			}

			case MED82_EMenuActionType.NCD:
			{
				ACE_Medical_VitalsComponent vitals = ACE_Medical_VitalsComponent.Cast(patient.FindComponent(ACE_Medical_VitalsComponent));
				return vitals && vitals.HasTensionPneumothorax() && effect.CanApplyEffect(patient, medicEntity, failReason);
			}

			default:
				return effect.CanApplyEffect(patient, medicEntity, failReason);
		}

		return false;
	}

	protected bool ApplySpecificConsumableItem(
		notnull SCR_ChimeraCharacter patient,
		notnull IEntity medicEntity,
		notnull IEntity item,
		bool deleteAfterApply
	)
	{
		SCR_ConsumableItemComponent consumableComp = SCR_ConsumableItemComponent.Cast(item.FindComponent(SCR_ConsumableItemComponent));
		if (!consumableComp)
			return false;

		SCR_ConsumableEffectBase effect = consumableComp.GetConsumableEffect();
		if (!effect)
			return false;

		SCR_EConsumableFailReason failReason = SCR_EConsumableFailReason.NONE;
		if (!effect.CanApplyEffect(patient, medicEntity, failReason))
			return false;

		consumableComp.MED82_SpawnLitterIfEnabled(patient);
		effect.ApplyEffect(patient, medicEntity, item, null);
		if (item && !item.IsDeleted())
			consumableComp.ModeClear(EGadgetMode.IN_HAND);

		if (deleteAfterApply && item && !item.IsDeleted())
			RplComponent.DeleteRplEntity(item, false);

		return true;
	}

	protected bool ExecuteConsumableActionServer(
		notnull SCR_ChimeraCharacter patient,
		notnull IEntity medicEntity,
		notnull IEntity item,
		int actionType,
		ECharacterHitZoneGroup bodyPartGroup,
		int authorId
	)
	{
		MED82_AccessComponent accessComp = MED82_AccessComponent.Cast(patient.FindComponent(MED82_AccessComponent));
		ACE_Medical_MedicationComponent medComp = ACE_Medical_MedicationComponent.Cast(patient.FindComponent(ACE_Medical_MedicationComponent));
		SCR_ConsumableItemComponent consumableComp = SCR_ConsumableItemComponent.Cast(item.FindComponent(SCR_ConsumableItemComponent));
		MED82_EAccessSite site = MED82_AccessComponent.HitZoneGroupToAccessSite(bodyPartGroup);

		switch (actionType)
		{
			case MED82_EMenuActionType.ESTABLISH_IV_16G:
			{
				if (accessComp && accessComp.TryEstablishAccess(site, MED82_EAccessType.IV_16G))
				{
					if (consumableComp)
					{
						consumableComp.MED82_SpawnLitterIfEnabled(patient);
						consumableComp.ModeClear(EGadgetMode.IN_HAND);
					}
					if (!item.IsDeleted())
						RplComponent.DeleteRplEntity(item, false);
					if (authorId > 0)
						SCR_NotificationsComponent.SendToPlayer(authorId, ENotification.MED82_IV_ESTABLISHED);
					if (medComp)
						medComp.AddLogEntry("#MED82-Log_IVEstablished", authorId);
					return true;
				}
				return false;
			}

			case MED82_EMenuActionType.ESTABLISH_IV_20G:
			{
				if (accessComp && accessComp.TryEstablishAccess(site, MED82_EAccessType.IV_20G))
				{
					if (consumableComp)
					{
						consumableComp.MED82_SpawnLitterIfEnabled(patient);
						consumableComp.ModeClear(EGadgetMode.IN_HAND);
					}
					if (!item.IsDeleted())
						RplComponent.DeleteRplEntity(item, false);
					if (authorId > 0)
						SCR_NotificationsComponent.SendToPlayer(authorId, ENotification.MED82_IV_ESTABLISHED);
					if (medComp)
						medComp.AddLogEntry("#MED82-Log_IV20GEstablished", authorId);
					return true;
				}
				return false;
			}

			case MED82_EMenuActionType.ESTABLISH_IO:
			{
				if (accessComp && accessComp.TryEstablishAccess(MED82_EAccessSite.STERNUM, MED82_EAccessType.IO_FAST1))
				{
					if (consumableComp)
					{
						consumableComp.MED82_SpawnLitterIfEnabled(patient);
						consumableComp.ModeClear(EGadgetMode.IN_HAND);
					}
					if (!item.IsDeleted())
						RplComponent.DeleteRplEntity(item, false);
					if (authorId > 0)
						SCR_NotificationsComponent.SendToPlayer(authorId, ENotification.MED82_IO_ESTABLISHED);
					if (medComp)
						medComp.AddLogEntry("#MED82-Log_IOEstablished", authorId);
					return true;
				}
				return false;
			}

			case MED82_EMenuActionType.ADMIN_BLOOD_BAG:
			case MED82_EMenuActionType.ADMIN_PLASMA_BAG:
			case MED82_EMenuActionType.ADMIN_SALINE_BAG:
				return ApplySpecificConsumableItem(patient, medicEntity, item, false);

			case MED82_EMenuActionType.ADMIN_FENTANYL:
			case MED82_EMenuActionType.ADMIN_TXA:
			case MED82_EMenuActionType.ADMIN_AMIODARONE:
			case MED82_EMenuActionType.ADMIN_LIDOCAINE:
			case MED82_EMenuActionType.ADMIN_ONDANSETRON:
			case MED82_EMenuActionType.ADMIN_NOREPINEPHRINE:
			case MED82_EMenuActionType.ADMIN_MORPHINE:
			case MED82_EMenuActionType.ADMIN_EPINEPHRINE:
			case MED82_EMenuActionType.ADMIN_PHENYLEPHRINE:
			case MED82_EMenuActionType.ADMIN_METOPROLOL:
			case MED82_EMenuActionType.ADMIN_ATROPINE:
			case MED82_EMenuActionType.ADMIN_NALOXONE:
			case MED82_EMenuActionType.ADMIN_AMMONIUM_CARBONATE:
				return ApplySpecificConsumableItem(patient, medicEntity, item, true);

			case MED82_EMenuActionType.BANDAGE:
				return ApplyBandageItemServer(patient, medicEntity, item, bodyPartGroup, authorId);

			case MED82_EMenuActionType.TOURNIQUET_APPLY:
				return ApplyTourniquetItemServer(patient, medicEntity, item, bodyPartGroup, authorId);

			case MED82_EMenuActionType.SUTURE_SEVERE:
				return ApplySutureItemServer(patient, medicEntity, item, authorId);

			case MED82_EMenuActionType.CHEST_SEAL:
				return ApplyChestItemServer(patient, medicEntity, item, authorId, false);

			case MED82_EMenuActionType.NCD:
				return ApplyChestItemServer(patient, medicEntity, item, authorId, true);
		}

		return false;
	}

	protected void ClearAEDDeployedOnlyOnPatient(RplId patientId)
	{
		if (!Replication.IsServer() || !patientId.IsValid())
			return;

		SCR_ChimeraCharacter pat = SCR_ChimeraCharacter.Cast(Replication.FindItem(patientId));
		if (!pat)
			return;

		MED82_CardiacComponent cardiac = MED82_CardiacComponent.Cast(pat.FindComponent(MED82_CardiacComponent));
		if (cardiac)
			cardiac.SetAEDDeployedOnly(false);
	}

	protected void ClearPendingServerAction(bool resetMenuManaged = true)
	{
		if (resetMenuManaged && m_iPendingActionType == MED82_EMenuActionType.AED_ATTACH_PADS)
			ClearAEDDeployedOnlyOnPatient(m_PendingPatientId);

		if (resetMenuManaged && m_PendingItemId.IsValid())
		{
			IEntity pendingItem = FindEntityByRplId(m_PendingItemId);
			if (pendingItem && !pendingItem.IsDeleted())
			{
				SCR_ConsumableItemComponent comp = SCR_ConsumableItemComponent.Cast(pendingItem.FindComponent(SCR_ConsumableItemComponent));
				if (comp)
					comp.MED82_SetMenuManaged(false);
			}
		}

		if (m_PendingMedicCtrl)
			m_PendingMedicCtrl.m_OnItemUseFinishedInvoker.Remove(OnServerItemUseFinished);

		ScriptCallQueue callQueue = null;
		if (GetGame())
			callQueue = GetGame().GetCallqueue();
		if (callQueue)
			callQueue.Remove(OnServerPendingActionTimeout);

		m_PendingPatientId = RplId.Invalid();
		m_PendingItemId = RplId.Invalid();
		m_iPendingActionType = -1;
		m_ePendingBodyPart = ECharacterHitZoneGroup.VIRTUAL;
		m_iPendingAuthorId = 0;
		m_PendingMedicCtrl = null;
		m_fPendingStartWorldTime = 0.0;
	}

	protected void OnServerPendingActionTimeout()
	{
		if (!Replication.IsServer())
			return;

		ClearPendingServerAction();
		ClearTimedHelperActionServer();
		ServerPushSnapshotTick();
	}

	protected void ClearMenuManagedDeferred(IEntity item)
	{
		if (!item || item.IsDeleted())
			return;

		SCR_ConsumableItemComponent consumableComp = SCR_ConsumableItemComponent.Cast(item.FindComponent(SCR_ConsumableItemComponent));
		if (consumableComp)
			consumableComp.MED82_SetMenuManaged(false);
	}

	protected void OnServerItemUseFinished(IEntity item, bool successful, ItemUseParameters animParams)
	{
		if (!Replication.IsServer() || m_iPendingActionType == -1)
			return;

		bool isNullItemAEDBandage = (m_iPendingActionType == MED82_EMenuActionType.AED_ATTACH_PADS && !m_PendingItemId.IsValid());
		if (isNullItemAEDBandage)
		{
			if (item != null)
				return;

			if (animParams && m_PendingMedicCtrl)
			{
				SCR_ChimeraCharacter pendingMedicChar = SCR_ChimeraCharacter.Cast(m_PendingMedicCtrl.GetOwner());
				if (pendingMedicChar)
				{
					CharacterAnimationComponent pendingAnim = pendingMedicChar.GetAnimationComponent();
					if (pendingAnim)
					{
						int finishedCmd = animParams.GetCommandID();
						TAnimGraphCommand reviveCmd = pendingAnim.BindCommand("CMD_Revive");
						TAnimGraphCommand healOtherCmd = pendingAnim.BindCommand("CMD_HealOther");
						bool hasValidExpectedCmd = (reviveCmd >= 0 || healOtherCmd >= 0);
						if (finishedCmd >= 0 && hasValidExpectedCmd)
						{
							bool matchesRevive = (reviveCmd >= 0 && finishedCmd == reviveCmd);
							bool matchesHealOther = (healOtherCmd >= 0 && finishedCmd == healOtherCmd);
							if (!matchesRevive && !matchesHealOther)
								return;
						}
					}
				}
			}
		}
		else
		{
			if (!item || GetEntityRplId(item) != m_PendingItemId)
				return;
		}

		RplId patientId = m_PendingPatientId;
		int actionType = m_iPendingActionType;
		ECharacterHitZoneGroup bodyPart = m_ePendingBodyPart;
		int authorId = m_iPendingAuthorId;

		ClearPendingServerAction(!successful);

		if (successful && item && GetGame())
		{
			ScriptCallQueue callQueue = GetGame().GetCallqueue();
			if (callQueue)
				callQueue.CallLater(ClearMenuManagedDeferred, 0, false, item);
		}

		if (!successful)
		{
			ServerPushSnapshotTick();
			return;
		}

		SCR_ChimeraCharacter patient = SCR_ChimeraCharacter.Cast(Replication.FindItem(patientId));
		SCR_PlayerController ownerPC = SCR_PlayerController.Cast(GetOwner());
		if (!patient || !ownerPC)
		{
			if (isNullItemAEDBandage)
				ClearAEDDeployedOnlyOnPatient(patientId);
			return;
		}

		SCR_CharacterControllerComponent patientCtrl = SCR_CharacterControllerComponent.Cast(patient.GetCharacterController());
		if (patientCtrl && patientCtrl.GetLifeState() == ECharacterLifeState.DEAD)
		{
			if (isNullItemAEDBandage)
				ClearAEDDeployedOnlyOnPatient(patientId);
			return;
		}

		IEntity medicEntity = ownerPC.GetControlledEntity();
		if (!medicEntity || (!isNullItemAEDBandage && item.IsDeleted()))
		{
			if (isNullItemAEDBandage)
				ClearAEDDeployedOnlyOnPatient(patientId);
			return;
		}

		SCR_CharacterControllerComponent medicCtrl = SCR_CharacterControllerComponent.Cast(medicEntity.FindComponent(SCR_CharacterControllerComponent));
		if (medicCtrl && medicCtrl.GetLifeState() != ECharacterLifeState.ALIVE)
		{
			if (isNullItemAEDBandage)
				ClearAEDDeployedOnlyOnPatient(patientId);
			return;
		}

		if (medicEntity != patient && vector.DistanceSq(medicEntity.GetOrigin(), patient.GetOrigin()) > MAX_MONITOR_DISTANCE_SQ)
		{
			if (isNullItemAEDBandage)
				ClearAEDDeployedOnlyOnPatient(patientId);
			return;
		}

		if (actionType == MED82_EMenuActionType.AED_ATTACH_PADS)
		{
			if (!MED82_AEDComponent.HasAvailableAEDInInventory(medicEntity, patientId))
			{
				ClearAEDDeployedOnlyOnPatient(patientId);
				return;
			}
			CompleteAEDAttachPadsServer(patient, medicEntity, authorId);
			return;
		}

		if (!IsItemPossessedByMedic(item, medicEntity))
			return;

		if (!CanStartConsumableActionServer(patient, medicEntity, item, actionType, bodyPart))
			return;

		ExecuteConsumableActionServer(patient, medicEntity, item, actionType, bodyPart, authorId);
		ServerPushSnapshotTick();
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_ConsumableAnimFallback(RplId itemId, bool applyFallback)
	{
		if (!Replication.IsServer() || m_iPendingActionType == -1)
			return;

		bool isNullItemAEDBandage = (m_iPendingActionType == MED82_EMenuActionType.AED_ATTACH_PADS && !m_PendingItemId.IsValid());
		if (isNullItemAEDBandage)
		{
			if (itemId.IsValid())
				return;
		}
		else
		{
			if (itemId != m_PendingItemId)
				return;
			if (applyFallback && GetServerWorldTimeMs() - m_fPendingStartWorldTime < MIN_CONSUMABLE_FALLBACK_DELAY_MS)
				return;
		}

		RplId patientId = m_PendingPatientId;
		int actionType = m_iPendingActionType;
		ECharacterHitZoneGroup bodyPart = m_ePendingBodyPart;
		int authorId = m_iPendingAuthorId;

		ClearPendingServerAction(!applyFallback || !isNullItemAEDBandage);

		if (!applyFallback)
		{
			ServerPushSnapshotTick();
			return;
		}

		SCR_ChimeraCharacter patient = SCR_ChimeraCharacter.Cast(Replication.FindItem(patientId));
		SCR_PlayerController ownerPC = SCR_PlayerController.Cast(GetOwner());
		if (!patient || !ownerPC)
		{
			if (isNullItemAEDBandage)
				ClearAEDDeployedOnlyOnPatient(patientId);
			return;
		}

		SCR_CharacterControllerComponent patientCtrl = SCR_CharacterControllerComponent.Cast(patient.GetCharacterController());
		if (patientCtrl && patientCtrl.GetLifeState() == ECharacterLifeState.DEAD)
		{
			if (isNullItemAEDBandage)
				ClearAEDDeployedOnlyOnPatient(patientId);
			return;
		}

		IEntity medicEntity = ownerPC.GetControlledEntity();
		if (!medicEntity)
		{
			if (isNullItemAEDBandage)
				ClearAEDDeployedOnlyOnPatient(patientId);
			return;
		}

		SCR_CharacterControllerComponent medicCtrl = SCR_CharacterControllerComponent.Cast(medicEntity.FindComponent(SCR_CharacterControllerComponent));
		if (medicCtrl && medicCtrl.GetLifeState() != ECharacterLifeState.ALIVE)
		{
			if (isNullItemAEDBandage)
				ClearAEDDeployedOnlyOnPatient(patientId);
			return;
		}

		if (medicEntity != patient && vector.DistanceSq(medicEntity.GetOrigin(), patient.GetOrigin()) > MAX_MONITOR_DISTANCE_SQ)
		{
			if (isNullItemAEDBandage)
				ClearAEDDeployedOnlyOnPatient(patientId);
			return;
		}

		if (actionType == MED82_EMenuActionType.AED_ATTACH_PADS)
		{
			if (!MED82_AEDComponent.HasAvailableAEDInInventory(medicEntity, patientId))
			{
				ClearAEDDeployedOnlyOnPatient(patientId);
				return;
			}
			CompleteAEDAttachPadsServer(patient, medicEntity, authorId);
			return;
		}

		IEntity item = FindEntityByRplId(itemId);
		if (!item || item.IsDeleted())
			return;

		if (!IsItemPossessedByMedic(item, medicEntity))
			return;

		if (!CanStartConsumableActionServer(patient, medicEntity, item, actionType, bodyPart))
			return;

		ExecuteConsumableActionServer(patient, medicEntity, item, actionType, bodyPart, authorId);
		ServerPushSnapshotTick();
	}

	protected ItemUseParameters BuildConsumableAnimParams(
		notnull SCR_ChimeraCharacter medicChar,
		notnull SCR_ChimeraCharacter patient,
		notnull IEntity item,
		notnull SCR_ConsumableEffectBase effect,
		ECharacterHitZoneGroup bodyPartGroup
	)
	{
		bool isSelf = (patient == medicChar);

		TAnimGraphCommand desiredCmd;
		if (isSelf)
			desiredCmd = effect.GetApplyToSelfAnimCmnd(medicChar);
		else
			desiredCmd = effect.GetApplyToOtherAnimCmnd(medicChar);

		if (!isSelf)
		{
			SCR_CharacterControllerComponent targetCtrl = SCR_CharacterControllerComponent.Cast(patient.GetCharacterController());
			SCR_ConsumableEffectHealthItems healthEffect = SCR_ConsumableEffectHealthItems.Cast(effect);
			if (targetCtrl && targetCtrl.IsUnconscious() && healthEffect)
			{
				TAnimGraphCommand reviveCmd = healthEffect.GetReviveAnimCmnd(medicChar);
				if (reviveCmd >= 0)
					desiredCmd = reviveCmd;
			}
		}

		if (desiredCmd < 0)
			return null;

		float duration = effect.GetApplyToOtherDuraction();
		if (isSelf)
		{
			ItemUseParameters selfParams = effect.GetAnimationParameters(item, patient, bodyPartGroup);
			if (selfParams && selfParams.GetMaxAnimLength() > 0)
				duration = selfParams.GetMaxAnimLength();
		}
		if (duration <= 0)
			duration = 3.0;

		int bodyPartInt = 0;
		SCR_CharacterDamageManagerComponent targetDmgMgr = SCR_CharacterDamageManagerComponent.Cast(patient.GetDamageManager());
		if (targetDmgMgr)
			bodyPartInt = targetDmgMgr.FindAssociatedBandagingBodyPart(bodyPartGroup);

		ItemUseParameters params = new ItemUseParameters();
		params.SetEntity(item);
		params.SetAllowMovementDuringAction(false);
		params.SetKeepInHandAfterSuccess(false);
		params.SetCommandID(desiredCmd);
		params.SetCommandIntArg(1);
		params.SetCommandFloatArg(0.0);
		params.SetMaxAnimLength(duration);
		params.SetIntParam(bodyPartInt);
		return params;
	}

	protected void StopLocalEquipPoll()
	{
		ScriptCallQueue callQueue = null;
		if (GetGame())
			callQueue = GetGame().GetCallqueue();
		if (callQueue)
			callQueue.Remove(PollLocalEquipAndStartAnim);

		if (m_LocalAnimItemId.IsValid())
		{
			IEntity item = FindEntityByRplId(m_LocalAnimItemId);
			if (item && !item.IsDeleted())
			{
				SCR_ConsumableItemComponent consumableComp = SCR_ConsumableItemComponent.Cast(item.FindComponent(SCR_ConsumableItemComponent));
				if (consumableComp)
					consumableComp.MED82_SetMenuManaged(false);
			}
		}

		m_LocalAnimPatientId = RplId.Invalid();
		m_LocalAnimItemId = RplId.Invalid();
		m_eLocalAnimBodyPart = ECharacterHitZoneGroup.VIRTUAL;
		m_iLocalEquipRetries = 0;
		m_bLocalEquipRequested = false;
		m_bLocalAnimIsAEDBandage = false;
	}

	protected bool TryTriggerLocalAEDBandageCommand(
		notnull SCR_CharacterControllerComponent medicCtrl,
		TAnimGraphCommand cmdId,
		int bodyPartInt
	)
	{
		if (cmdId < 0)
			return false;

		ItemUseParameters params = new ItemUseParameters();
		params.SetEntity(null);
		params.SetAllowMovementDuringAction(false);
		params.SetKeepInHandAfterSuccess(false);
		params.SetCommandID(cmdId);
		params.SetCommandIntArg(1);
		params.SetCommandFloatArg(0.0);
		params.SetMaxAnimLength(4.0);
		params.SetIntParam(bodyPartInt);

		return medicCtrl.TryUseItemOverrideParams(params);
	}

	protected bool TryTriggerLocalAEDBandageAnim(
		notnull SCR_ChimeraCharacter medicChar,
		notnull SCR_CharacterControllerComponent medicCtrl,
		notnull SCR_ChimeraCharacter patient
	)
	{
		CharacterAnimationComponent animComp = medicChar.GetAnimationComponent();
		if (!animComp)
			return false;

		int bodyPartInt = 0;
		SCR_CharacterDamageManagerComponent targetDmgMgr = SCR_CharacterDamageManagerComponent.Cast(patient.GetDamageManager());
		if (targetDmgMgr)
			bodyPartInt = targetDmgMgr.FindAssociatedBandagingBodyPart(ECharacterHitZoneGroup.UPPERTORSO);

		// Vanilla bandage-other commands ONLY (never CMD_HealSelf, which bandages the medic's own chest).
		SCR_CharacterControllerComponent targetCtrl = SCR_CharacterControllerComponent.Cast(patient.GetCharacterController());
		bool patientUnconscious = (targetCtrl && targetCtrl.IsUnconscious());
		if (patientUnconscious)
		{
			if (TryTriggerLocalAEDBandageCommand(medicCtrl, animComp.BindCommand("CMD_Revive"), bodyPartInt))
				return true;

			return TryTriggerLocalAEDBandageCommand(medicCtrl, animComp.BindCommand("CMD_HealOther"), bodyPartInt);
		}

		if (TryTriggerLocalAEDBandageCommand(medicCtrl, animComp.BindCommand("CMD_HealOther"), bodyPartInt))
			return true;

		return TryTriggerLocalAEDBandageCommand(medicCtrl, animComp.BindCommand("CMD_Revive"), bodyPartInt);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_StartAEDBandageAnim(RplId patientId)
	{
		StopLocalEquipPoll();

		PlayerController pc = PlayerController.Cast(GetOwner());
		if (!pc)
			return;

		SCR_ChimeraCharacter medicChar = SCR_ChimeraCharacter.Cast(pc.GetControlledEntity());
		SCR_ChimeraCharacter patient = SCR_ChimeraCharacter.Cast(Replication.FindItem(patientId));
		if (!medicChar || !patient)
		{
			Rpc(RpcAsk_ConsumableAnimFallback, RplId.Invalid(), true);
			return;
		}

		SCR_CharacterControllerComponent medicCtrl = SCR_CharacterControllerComponent.Cast(medicChar.GetCharacterController());
		if (!medicCtrl || medicCtrl.GetLifeState() != ECharacterLifeState.ALIVE)
		{
			Rpc(RpcAsk_ConsumableAnimFallback, RplId.Invalid(), false);
			return;
		}

		m_LocalAnimPatientId = patientId;
		m_LocalAnimItemId = RplId.Invalid();
		m_eLocalAnimBodyPart = ECharacterHitZoneGroup.UPPERTORSO;
		m_iLocalEquipRetries = 0;
		m_bLocalEquipRequested = false;
		m_bLocalAnimIsAEDBandage = true;

		ScriptCallQueue callQueue = null;
		if (GetGame())
			callQueue = GetGame().GetCallqueue();
		if (callQueue)
			callQueue.CallLater(PollLocalEquipAndStartAnim, EQUIP_POLL_MS, true);
		else if (!TryTriggerLocalAEDBandageAnim(medicChar, medicCtrl, patient))
			Rpc(RpcAsk_ConsumableAnimFallback, RplId.Invalid(), true);
	}

	protected bool TryTriggerLocalItemUse(
		notnull SCR_ChimeraCharacter medicChar,
		notnull SCR_CharacterControllerComponent medicCtrl,
		notnull SCR_ChimeraCharacter patient,
		notnull IEntity item,
		ECharacterHitZoneGroup bodyPartGroup
	)
	{
		SCR_ConsumableItemComponent consumableComp = SCR_ConsumableItemComponent.Cast(item.FindComponent(SCR_ConsumableItemComponent));
		if (!consumableComp)
			return false;

		SCR_ConsumableEffectBase effect = consumableComp.GetConsumableEffect();
		if (!effect)
		{
			consumableComp.MED82_SetMenuManaged(false);
			return false;
		}

		ItemUseParameters params = BuildConsumableAnimParams(medicChar, patient, item, effect, bodyPartGroup);
		if (!params)
		{
			consumableComp.MED82_SetMenuManaged(false);
			return false;
		}

		consumableComp.MED82_SetMenuManaged(true);
		consumableComp.SetTargetCharacter(patient);

		if (patient == medicChar && (params.GetIntParam() == EBandagingAnimationBodyParts.LeftLeg || params.GetIntParam() == EBandagingAnimationBodyParts.RightLeg))
		{
			if (medicCtrl.GetStance() == ECharacterStance.STAND)
				medicCtrl.SetStanceChange(ECharacterStanceChange.STANCECHANGE_TOCROUCH);
		}

		if (!medicCtrl.TryUseItemOverrideParams(params))
		{
			consumableComp.MED82_SetMenuManaged(false);
			return false;
		}

		return true;
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_StartConsumableAnim(RplId patientId, RplId itemId, int bodyPartGroup)
	{
		StopLocalEquipPoll();

		PlayerController pc = PlayerController.Cast(GetOwner());
		if (!pc)
			return;

		SCR_ChimeraCharacter medicChar = SCR_ChimeraCharacter.Cast(pc.GetControlledEntity());
		SCR_ChimeraCharacter patient = SCR_ChimeraCharacter.Cast(Replication.FindItem(patientId));
		IEntity item = FindEntityByRplId(itemId);
		if (!medicChar || !patient || !item || item.IsDeleted())
		{
			Rpc(RpcAsk_ConsumableAnimFallback, itemId, false);
			return;
		}

		SCR_CharacterControllerComponent medicCtrl = SCR_CharacterControllerComponent.Cast(medicChar.GetCharacterController());
		if (!medicCtrl || medicCtrl.GetLifeState() != ECharacterLifeState.ALIVE)
		{
			Rpc(RpcAsk_ConsumableAnimFallback, itemId, false);
			return;
		}

		if (medicCtrl.IsUsingItem())
		{
			Rpc(RpcAsk_ConsumableAnimFallback, itemId, false);
			return;
		}

		if (medicCtrl.GetAttachedGadgetAtLeftHandSlot() == item)
		{
			if (!TryTriggerLocalItemUse(medicChar, medicCtrl, patient, item, bodyPartGroup))
				Rpc(RpcAsk_ConsumableAnimFallback, itemId, true);
			return;
		}

		SCR_GadgetManagerComponent gadgetMgr = SCR_GadgetManagerComponent.GetGadgetManager(medicChar);
		if (!gadgetMgr)
		{
			if (!TryTriggerLocalItemUse(medicChar, medicCtrl, patient, item, bodyPartGroup))
				Rpc(RpcAsk_ConsumableAnimFallback, itemId, true);
			return;
		}

		SCR_ConsumableItemComponent consumableComp = SCR_ConsumableItemComponent.Cast(item.FindComponent(SCR_ConsumableItemComponent));
		if (consumableComp)
		{
			consumableComp.MED82_SetMenuManaged(true);
			consumableComp.SetTargetCharacter(patient);
		}

		IEntity heldGadget = gadgetMgr.GetHeldGadget();
		if (heldGadget && heldGadget != item)
		{
			gadgetMgr.RemoveHeldGadget();
			m_bLocalEquipRequested = false;
		}
		else
		{
			gadgetMgr.SetGadgetMode(item, EGadgetMode.IN_HAND);
			m_bLocalEquipRequested = true;
		}

		m_LocalAnimPatientId = patientId;
		m_LocalAnimItemId = itemId;
		m_eLocalAnimBodyPart = bodyPartGroup;
		m_iLocalEquipRetries = 0;

		ScriptCallQueue callQueue = null;
		if (GetGame())
			callQueue = GetGame().GetCallqueue();
		if (callQueue)
			callQueue.CallLater(PollLocalEquipAndStartAnim, EQUIP_POLL_MS, true);
	}

	protected void PollLocalEquipAndStartAnim()
	{
		RplId itemId = m_LocalAnimItemId;
		RplId patientId = m_LocalAnimPatientId;
		ECharacterHitZoneGroup bodyPartGroup = m_eLocalAnimBodyPart;
		bool isAEDBandage = m_bLocalAnimIsAEDBandage;

		PlayerController pc = PlayerController.Cast(GetOwner());
		if (!pc)
		{
			IEntity orphanItem = FindEntityByRplId(itemId);
			if (orphanItem && !orphanItem.IsDeleted())
			{
				SCR_ConsumableItemComponent orphanComp = SCR_ConsumableItemComponent.Cast(orphanItem.FindComponent(SCR_ConsumableItemComponent));
				if (orphanComp)
					orphanComp.MED82_SetMenuManaged(false);
			}
			StopLocalEquipPoll();
			return;
		}

		SCR_ChimeraCharacter medicChar = SCR_ChimeraCharacter.Cast(pc.GetControlledEntity());
		SCR_ChimeraCharacter patient = SCR_ChimeraCharacter.Cast(Replication.FindItem(patientId));

		if (isAEDBandage)
		{
			if (!medicChar || !patient)
			{
				StopLocalEquipPoll();
				Rpc(RpcAsk_ConsumableAnimFallback, RplId.Invalid(), false);
				return;
			}

			SCR_CharacterControllerComponent aedMedicCtrl = SCR_CharacterControllerComponent.Cast(medicChar.GetCharacterController());
			if (!aedMedicCtrl || aedMedicCtrl.GetLifeState() != ECharacterLifeState.ALIVE)
			{
				StopLocalEquipPoll();
				Rpc(RpcAsk_ConsumableAnimFallback, RplId.Invalid(), false);
				return;
			}

			// Wait for Phase 1 helper compartment exit to finish before starting empty-handed bandage anim
			if (medicChar.IsInVehicle() || aedMedicCtrl.IsUsingItem())
			{
				m_iLocalEquipRetries++;
				if (m_iLocalEquipRetries >= MAX_EQUIP_RETRIES)
				{
					StopLocalEquipPoll();
					Rpc(RpcAsk_ConsumableAnimFallback, RplId.Invalid(), true);
				}
				return;
			}

			// Stow any held gadget (e.g. AED) so medic does not bandage while holding the AED box
			SCR_GadgetManagerComponent aedGadgetMgr = SCR_GadgetManagerComponent.GetGadgetManager(medicChar);
			if (aedGadgetMgr && aedGadgetMgr.GetHeldGadget())
			{
				if (!m_bLocalEquipRequested)
				{
					aedGadgetMgr.RemoveHeldGadget();
					m_bLocalEquipRequested = true;
				}
				m_iLocalEquipRetries++;
				if (m_iLocalEquipRetries < MAX_EQUIP_RETRIES)
					return;
			}

			StopLocalEquipPoll();
			if (!TryTriggerLocalAEDBandageAnim(medicChar, aedMedicCtrl, patient))
				Rpc(RpcAsk_ConsumableAnimFallback, RplId.Invalid(), true);
			return;
		}

		IEntity item = FindEntityByRplId(itemId);
		if (!medicChar || !patient || !item || item.IsDeleted())
		{
			if (item && !item.IsDeleted())
			{
				SCR_ConsumableItemComponent abortComp = SCR_ConsumableItemComponent.Cast(item.FindComponent(SCR_ConsumableItemComponent));
				if (abortComp)
					abortComp.MED82_SetMenuManaged(false);
			}
			StopLocalEquipPoll();
			Rpc(RpcAsk_ConsumableAnimFallback, itemId, false);
			return;
		}

		SCR_CharacterControllerComponent medicCtrl = SCR_CharacterControllerComponent.Cast(medicChar.GetCharacterController());
		if (!medicCtrl || medicCtrl.GetLifeState() != ECharacterLifeState.ALIVE)
		{
			SCR_ConsumableItemComponent failComp = SCR_ConsumableItemComponent.Cast(item.FindComponent(SCR_ConsumableItemComponent));
			if (failComp)
				failComp.MED82_SetMenuManaged(false);
			StopLocalEquipPoll();
			Rpc(RpcAsk_ConsumableAnimFallback, itemId, false);
			return;
		}

		if (medicCtrl.GetAttachedGadgetAtLeftHandSlot() == item)
		{
			StopLocalEquipPoll();
			if (!TryTriggerLocalItemUse(medicChar, medicCtrl, patient, item, bodyPartGroup))
				Rpc(RpcAsk_ConsumableAnimFallback, itemId, true);
			return;
		}

		if (!m_bLocalEquipRequested)
		{
			SCR_GadgetManagerComponent gadgetMgr = SCR_GadgetManagerComponent.GetGadgetManager(medicChar);
			if (!gadgetMgr || !gadgetMgr.GetHeldGadget())
			{
				if (gadgetMgr)
					gadgetMgr.SetGadgetMode(item, EGadgetMode.IN_HAND);
				m_bLocalEquipRequested = true;
			}
		}

		m_iLocalEquipRetries++;
		if (m_iLocalEquipRetries >= MAX_EQUIP_RETRIES)
		{
			StopLocalEquipPoll();
			if (!TryTriggerLocalItemUse(medicChar, medicCtrl, patient, item, bodyPartGroup))
				Rpc(RpcAsk_ConsumableAnimFallback, itemId, true);
		}
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_PerformMenuAction(RplId patientId, int actionType, int bodyPartGroup)
	{
		if (!Replication.IsServer())
			return;

		float nowMs = GetServerWorldTimeMs();
		if (IsRpcOnCooldown(nowMs, m_fLastMenuActionRpcTime))
			return;
		m_fLastMenuActionRpcTime = nowMs;

		if (!IsValidBodyPartGroup(bodyPartGroup))
			return;

		SCR_ChimeraCharacter patient = SCR_ChimeraCharacter.Cast(Replication.FindItem(patientId));
		if (!patient)
			return;

		if (actionType != MED82_EMenuActionType.CHECK_VITALS)
		{
			SCR_CharacterControllerComponent patientCtrl = SCR_CharacterControllerComponent.Cast(patient.GetCharacterController());
			if (patientCtrl && patientCtrl.GetLifeState() == ECharacterLifeState.DEAD)
				return;
		}

		SCR_PlayerController ownerPC = SCR_PlayerController.Cast(GetOwner());
		if (!ownerPC)
			return;

		IEntity medicEntity = ownerPC.GetControlledEntity();
		if (!medicEntity)
			return;

		SCR_CharacterControllerComponent medicCtrl = SCR_CharacterControllerComponent.Cast(medicEntity.FindComponent(SCR_CharacterControllerComponent));
		if (medicCtrl && medicCtrl.GetLifeState() != ECharacterLifeState.ALIVE)
			return;

		if (medicEntity != patient)
		{
			float maxDistSq = MAX_TREATMENT_DISTANCE_SQ;
			if (actionType == MED82_EMenuActionType.CHECK_VITALS)
				maxDistSq = MAX_MONITOR_DISTANCE_SQ;

			if (vector.DistanceSq(medicEntity.GetOrigin(), patient.GetOrigin()) > maxDistSq)
				return;
		}
		else if (actionType == MED82_EMenuActionType.AED_ATTACH_PADS || actionType == MED82_EMenuActionType.AED_DETACH_PADS
			|| actionType == MED82_EMenuActionType.AED_ANALYZE || actionType == MED82_EMenuActionType.AED_CHARGE || actionType == MED82_EMenuActionType.AED_SHOCK)
		{
			return;
		}

		int authorId = ownerPC.GetPlayerId();

		if (actionType == MED82_EMenuActionType.ESTABLISH_IO)
		{
			if ((medicCtrl && medicCtrl.IsUsingItem()) || m_iPendingActionType != -1 || m_iTimedActionType != -1)
				return;

			if (TryStartSternalIOHelperServer(patient, medicEntity, authorId))
				return;
		}

		if (actionType == MED82_EMenuActionType.SUTURE_SEVERE)
		{
			if ((medicCtrl && medicCtrl.IsUsingItem()) || m_iPendingActionType != -1 || m_iTimedActionType != -1)
				return;

			if (TryStartSurgicalKitHelperServer(patient, medicEntity, authorId))
				return;
		}

		if (IsConsumableMenuAction(actionType))
		{
			if ((medicCtrl && medicCtrl.IsUsingItem()) || m_iPendingActionType != -1 || m_iTimedActionType != -1)
				return;

			IEntity item = FindConsumableForMenuAction(medicEntity, actionType);
			if (!item || !CanStartConsumableActionServer(patient, medicEntity, item, actionType, bodyPartGroup))
			{
				ServerPushSnapshotTick();
				return;
			}

			RplId itemId = GetEntityRplId(item);
			SCR_ConsumableItemComponent consumableComp = SCR_ConsumableItemComponent.Cast(item.FindComponent(SCR_ConsumableItemComponent));
			SCR_ConsumableEffectBase effect;
			if (consumableComp)
				effect = consumableComp.GetConsumableEffect();

			if (!itemId.IsValid() || !consumableComp || !effect || !medicCtrl)
			{
				ExecuteConsumableActionServer(patient, medicEntity, item, actionType, bodyPartGroup, authorId);
				ServerPushSnapshotTick();
				return;
			}

			consumableComp.MED82_SetMenuManaged(true);
			consumableComp.SetTargetCharacter(patient);

			m_PendingPatientId = patientId;
			m_PendingItemId = itemId;
			m_iPendingActionType = actionType;
			m_ePendingBodyPart = bodyPartGroup;
			m_iPendingAuthorId = authorId;
			m_PendingMedicCtrl = medicCtrl;
			m_fPendingStartWorldTime = GetServerWorldTimeMs();

			medicCtrl.m_OnItemUseFinishedInvoker.Insert(OnServerItemUseFinished);

			float dur = effect.GetApplyToOtherDuraction();
			if (dur < 2.0)
				dur = 4.0;
			int timeoutMs = Math.Round((dur + 8.0) * 1000.0);
			ScriptCallQueue callQueue = null;
			if (GetGame())
				callQueue = GetGame().GetCallqueue();
			if (callQueue)
			{
				callQueue.Remove(OnServerPendingActionTimeout);
				callQueue.CallLater(OnServerPendingActionTimeout, timeoutMs, false);
			}

			Rpc(RpcDo_StartConsumableAnim, patientId, itemId, bodyPartGroup);
			return;
		}

		switch (actionType)
		{
			case MED82_EMenuActionType.CHECK_VITALS:
			{
				ServerPushSnapshotTick();
				break;
			}

			case MED82_EMenuActionType.AED_ATTACH_PADS:
			{
				OnServerRequestAEDAttachPads(patient, medicEntity, authorId);
				break;
			}

			case MED82_EMenuActionType.AED_DETACH_PADS:
			{
				OnServerRequestAEDDetachPads(patient, medicEntity, authorId);
				break;
			}

			case MED82_EMenuActionType.AED_ANALYZE:
			{
				OnServerRequestAEDAnalyze(patient, medicEntity, authorId);
				break;
			}

			case MED82_EMenuActionType.AED_CHARGE:
			{
				OnServerRequestAEDChargeAction(patient, medicEntity, authorId);
				break;
			}

			case MED82_EMenuActionType.AED_SHOCK:
			{
				OnServerRequestAEDShockAction(patient, medicEntity, authorId);
				break;
			}

			case MED82_EMenuActionType.TOURNIQUET_REMOVE:
			{
				OnServerRequestRemoveTourniquet(patient, medicEntity, bodyPartGroup, authorId);
				break;
			}

			case MED82_EMenuActionType.CPR:
			{
				OnServerRequestCPR(patient, medicEntity, authorId);
				break;
			}

			case MED82_EMenuActionType.RESET_BROKEN_BONE:
			{
				OnServerRequestResetBone(patient, medicEntity, bodyPartGroup, authorId);
				break;
			}
		}
	}

	protected bool IsLimbGroup(ECharacterHitZoneGroup group)
	{
		return group == ECharacterHitZoneGroup.LEFTARM || group == ECharacterHitZoneGroup.RIGHTARM
			|| group == ECharacterHitZoneGroup.LEFTLEG || group == ECharacterHitZoneGroup.RIGHTLEG;
	}

	protected bool ApplyBandageItemServer(notnull SCR_ChimeraCharacter patient, notnull IEntity medicEntity, notnull IEntity bandage, ECharacterHitZoneGroup group, int authorId)
	{
		SCR_CharacterDamageManagerComponent dmgMgr = SCR_CharacterDamageManagerComponent.Cast(patient.GetDamageManager());
		if (!dmgMgr)
			return false;

		MED82_EBleedingBit regionBit = MED82_MonitorSnapshot.GroupToRegionBit(group);
		if (regionBit == 0)
			return false;

		if (!IsRegionBleedingServer(dmgMgr, regionBit))
			return false;

		SCR_ConsumableItemComponent bandageItem = SCR_ConsumableItemComponent.Cast(bandage.FindComponent(SCR_ConsumableItemComponent));
		SCR_ConsumableEffectBase bandageEffect;
		if (bandageItem)
			bandageEffect = bandageItem.GetConsumableEffect();

		array<ECharacterHitZoneGroup> groups = {};
		GetRegionGroups(regionBit, group, groups);

		for (int g = 0; g < groups.Count(); g++)
		{
			ECharacterHitZoneGroup targetGroup = groups[g];
			if (!GroupHasBleedingEffect(dmgMgr, targetGroup))
				continue;

			bool appliedByItem = false;
			if (bandageEffect)
			{
				ItemUseParameters animParams = bandageEffect.GetAnimationParameters(bandage, patient, targetGroup);
				if (animParams)
				{
					bandageEffect.ApplyEffect(patient, medicEntity, bandage, animParams);
					appliedByItem = true;
				}
			}

			if (!appliedByItem)
				ApplyBandageEffectToGroup(dmgMgr, medicEntity, targetGroup);
		}

		array<HitZone> hitZones = {};
		dmgMgr.GetAllHitZones(hitZones);
		foreach (HitZone hitZone : hitZones)
		{
			if (!hitZone || MED82_MonitorSnapshot.HitZoneToRegionBit(hitZone) != regionBit)
				continue;

			SCR_CharacterHitZone charHZ = SCR_CharacterHitZone.Cast(hitZone);
			if (!charHZ || !HitZoneHasBleedingEffect(dmgMgr, hitZone))
				continue;

			ECharacterHitZoneGroup hzGroup = charHZ.GetHitZoneGroup();
			if (groups.Contains(hzGroup))
			{
				dmgMgr.RemoveGroupBleeding(hzGroup);
				continue;
			}

			array<ref SCR_PersistentDamageEffect> effects = {};
			dmgMgr.FindDamageEffectsOnHitZone(hitZone, effects);
			foreach (SCR_PersistentDamageEffect effect : effects)
			{
				if (effect && effect.GetDamageType() == EDamageType.BLEEDING)
					dmgMgr.TerminateDamageEffect(effect);
			}
		}

		if (!dmgMgr.IsBleeding())
			dmgMgr.RegenPhysicalHitZones(true);

		if (bandageItem)
		{
			bandageItem.MED82_SpawnLitterIfEnabled(patient);
			bandageItem.ModeClear(EGadgetMode.IN_HAND);
		}

		if (!bandage.IsDeleted())
			RplComponent.DeleteRplEntity(bandage, false);

		ACE_Medical_MedicationComponent medComp = ACE_Medical_MedicationComponent.Cast(patient.FindComponent(ACE_Medical_MedicationComponent));
		if (medComp)
			medComp.AddLogEntry("Bandage Applied", authorId);

		return true;
	}

	protected void GetRegionGroups(MED82_EBleedingBit regionBit, ECharacterHitZoneGroup selectedGroup, notnull array<ECharacterHitZoneGroup> groups)
	{
		groups.Clear();
		if (regionBit == MED82_EBleedingBit.HEAD)
			groups.Insert(ECharacterHitZoneGroup.HEAD);
		else if (regionBit == MED82_EBleedingBit.CHEST)
		{
			groups.Insert(ECharacterHitZoneGroup.UPPERTORSO);
			groups.Insert(ECharacterHitZoneGroup.LOWERTORSO);
		}
		else
			groups.Insert(selectedGroup);
	}

	protected void ApplyBandageEffectToGroup(notnull SCR_CharacterDamageManagerComponent dmgMgr, IEntity medicEntity, ECharacterHitZoneGroup targetGroup)
	{
		array<HitZone> groupHitZones = {};
		dmgMgr.GetHitZonesOfGroup(targetGroup, groupHitZones);
		if (groupHitZones.IsEmpty())
		{
			dmgMgr.RemoveGroupBleeding(targetGroup);
			return;
		}

		SCR_BandageDamageEffect bandageEffect = new SCR_BandageDamageEffect();
		bandageEffect.SetInstigator(Instigator.CreateInstigator(medicEntity));
		bandageEffect.SetDamageType(bandageEffect.GetDefaultDamageType());
		bandageEffect.SetAffectedHitZone(groupHitZones[0]);
		dmgMgr.AddDamageEffect(bandageEffect);
	}

	protected bool HitZoneHasBleedingEffect(notnull SCR_CharacterDamageManagerComponent dmgMgr, notnull HitZone hitZone)
	{
		array<ref SCR_PersistentDamageEffect> effects = {};
		dmgMgr.FindDamageEffectsOnHitZone(hitZone, effects);
		foreach (SCR_PersistentDamageEffect effect : effects)
		{
			SCR_BleedingDamageEffect bleedingEffect = SCR_BleedingDamageEffect.Cast(effect);
			if (bleedingEffect && bleedingEffect.GetDPS() > 0)
				return true;
		}

		return false;
	}

	protected bool GroupHasBleedingEffect(notnull SCR_CharacterDamageManagerComponent dmgMgr, ECharacterHitZoneGroup group)
	{
		array<HitZone> groupHitZones = {};
		dmgMgr.GetHitZonesOfGroup(group, groupHitZones);
		foreach (HitZone hitZone : groupHitZones)
		{
			if (hitZone && HitZoneHasBleedingEffect(dmgMgr, hitZone))
				return true;
		}

		return false;
	}

	protected bool IsRegionBleedingServer(notnull SCR_CharacterDamageManagerComponent dmgMgr, MED82_EBleedingBit regionBit)
	{
		array<HitZone> hitZones = {};
		dmgMgr.GetAllHitZones(hitZones);
		foreach (HitZone hitZone : hitZones)
		{
			if (!hitZone || MED82_MonitorSnapshot.HitZoneToRegionBit(hitZone) != regionBit)
				continue;

			if (HitZoneHasBleedingEffect(dmgMgr, hitZone))
				return true;
		}

		return false;
	}

	protected bool ApplyTourniquetItemServer(notnull SCR_ChimeraCharacter patient, notnull IEntity medicEntity, notnull IEntity tourniquet, ECharacterHitZoneGroup group, int authorId)
	{
		if (!IsLimbGroup(group))
			return false;

		SCR_CharacterDamageManagerComponent dmgMgr = SCR_CharacterDamageManagerComponent.Cast(patient.GetDamageManager());
		if (!dmgMgr || dmgMgr.GetGroupTourniquetted(group))
			return false;

		SCR_ConsumableItemComponent tqItem = SCR_ConsumableItemComponent.Cast(tourniquet.FindComponent(SCR_ConsumableItemComponent));
		if (tqItem)
			tqItem.ModeClear(EGadgetMode.IN_HAND);

		InventoryItemComponent tqInv = InventoryItemComponent.Cast(tourniquet.FindComponent(InventoryItemComponent));
		if (tqInv)
			tqInv.RequestUserLock(medicEntity, false);

		SCR_TourniquetStorageComponent tourniquetStorage = SCR_TourniquetStorageComponent.Cast(medicEntity.FindComponent(SCR_TourniquetStorageComponent));
		if (tourniquetStorage)
		{
			tourniquetStorage.AddTourniquetToSlot(patient, group, tourniquet);
			if (!dmgMgr.GetGroupTourniquetted(group))
				dmgMgr.SetTourniquettedGroup(group, true);
		}
		else
		{
			dmgMgr.SetTourniquettedGroup(group, true);
			if (!tourniquet.IsDeleted())
				RplComponent.DeleteRplEntity(tourniquet, false);
		}

		ACE_Medical_MedicationComponent medComp = ACE_Medical_MedicationComponent.Cast(patient.FindComponent(ACE_Medical_MedicationComponent));
		if (medComp)
			medComp.AddLogEntry("Tourniquet Applied", authorId);

		return true;
	}

	protected void OnServerRequestRemoveTourniquet(notnull SCR_ChimeraCharacter patient, notnull IEntity medicEntity, ECharacterHitZoneGroup group, int authorId)
	{
		if (!IsLimbGroup(group))
			return;

		if (m_iTimedActionType != -1 || m_iPendingActionType != -1)
			return;

		SCR_CharacterDamageManagerComponent dmgMgr = SCR_CharacterDamageManagerComponent.Cast(patient.GetDamageManager());
		if (!dmgMgr || !dmgMgr.GetGroupTourniquetted(group))
			return;

		bool isLowerLimb = (group == ECharacterHitZoneGroup.LEFTLEG || group == ECharacterHitZoneGroup.RIGHTLEG);
		ACE_EAnimationHelperID helperId;
		int placement;
		ResolveLimbHelperForPatient(patient, isLowerLimb, helperId, placement);

		if (TryStartTimedHelperActionServer(helperId, patient, medicEntity, MED82_EMenuActionType.TOURNIQUET_REMOVE, group, authorId, null, isLowerLimb, placement, 2.0))
			return;

		CompleteRemoveTourniquetServer(patient, medicEntity, group, authorId);
	}

	protected void CompleteRemoveTourniquetServer(notnull SCR_ChimeraCharacter patient, IEntity medicEntity, ECharacterHitZoneGroup group, int authorId)
	{
		SCR_CharacterDamageManagerComponent dmgMgr = SCR_CharacterDamageManagerComponent.Cast(patient.GetDamageManager());
		if (!dmgMgr || !dmgMgr.GetGroupTourniquetted(group))
			return;

		SCR_TourniquetStorageComponent tourniquetStorage = SCR_TourniquetStorageComponent.Cast(patient.FindComponent(SCR_TourniquetStorageComponent));
		bool returnedToInventory = false;
		if (tourniquetStorage)
			returnedToInventory = tourniquetStorage.RemoveTourniquetFromSlot(group, medicEntity);

		if (dmgMgr.GetGroupTourniquetted(group))
			dmgMgr.SetTourniquettedGroup(group, false);

		if (!returnedToInventory && medicEntity)
		{
			SCR_InventoryStorageManagerComponent invMgr = SCR_InventoryStorageManagerComponent.Cast(medicEntity.FindComponent(SCR_InventoryStorageManagerComponent));
			if (invMgr)
				invMgr.TrySpawnPrefabToStorage("{D70216B1B2889129}Prefabs/Items/Medicine/Tourniquet_01/Tourniquet_US_01.et");
		}

		ACE_Medical_MedicationComponent medComp = ACE_Medical_MedicationComponent.Cast(patient.FindComponent(ACE_Medical_MedicationComponent));
		if (medComp)
			medComp.AddLogEntry("Tourniquet Removed", authorId);

		ServerPushSnapshotTick();
	}

	protected void OnServerRequestCPR(notnull SCR_ChimeraCharacter patient, notnull IEntity medicEntity, int authorId)
	{
		if (medicEntity == patient)
			return;

		SCR_ChimeraCharacter medicChar = SCR_ChimeraCharacter.Cast(medicEntity);
		if (!medicChar || patient.IsInVehicle() || medicChar.IsInVehicle())
			return;

		SCR_CharacterControllerComponent patientCtrl = SCR_CharacterControllerComponent.Cast(patient.GetCharacterController());
		if (!patientCtrl || patientCtrl.GetLifeState() != ECharacterLifeState.INCAPACITATED)
			return;

		if (patientCtrl.ACE_Medical_GetUnconsciousPose() != ACE_Medical_EUnconsciousPose.BACK)
			return;

		ACE_Medical_VitalsComponent vitals = ACE_Medical_VitalsComponent.Cast(patient.FindComponent(ACE_Medical_VitalsComponent));
		if (!vitals || vitals.IsCPRPerformed())
			return;

		vector transform[4];
		GetCPREntryTransform(transform, patient, medicChar);

		if (IsCPRPositionObstructed(transform, medicChar))
			return;

		ACE_Medical_CPRHelperCompartment helper = ACE_Medical_CPRHelperCompartment.Cast(ACE_AnimationTools.AnimateWithHelperCompartment(ACE_EAnimationHelperID.CPR, medicChar, transform));
		if (!helper)
			return;

		helper.SetPatient(patient);

		ACE_Medical_MedicationComponent medComp = ACE_Medical_MedicationComponent.Cast(patient.FindComponent(ACE_Medical_MedicationComponent));
		if (medComp)
			medComp.AddLogEntry("CPR Started", authorId);

		ServerPushSnapshotTick();
	}

	protected void GetCPREntryTransform(out vector transform[4], IEntity patient, IEntity medic)
	{
		vector medicPos = medic.GetOrigin();
		vector bestTransform[4];

		for (int i = 0; i < 2; i++)
		{
			patient.GetWorldTransform(transform);
			vector angles = Math3D.MatrixToAngles(transform);
			if (i == 0)
				angles[0] = angles[0] + 90;
			else
				angles[0] = angles[0] - 90;

			Math3D.AnglesToMatrix(angles, transform);

			vector offset = {-0.3, 0, -0.8};
			if (i == 1)
				offset = {0.3, 0, -0.8};

			transform[3] = transform[3] + offset.Multiply3(transform);

			if (vector.DistanceSqXZ(medicPos, transform[3]) < vector.DistanceSqXZ(medicPos, bestTransform[3]))
				bestTransform = transform;
		}

		transform = bestTransform;
	}

	protected bool IsCPRPositionObstructed(vector transform[4], IEntity medic)
	{
		TraceOBB trace = new TraceOBB();
		trace.Exclude = medic;
		for (int i = 0; i < 3; i++)
		{
			trace.Mat[i] = transform[i];
		}

		trace.Maxs = {0.15, 0.15, 0.15};
		trace.Mins = {-0.15, -0.15, -0.15};
		trace.Start = transform[3] + Vector(0, 0.45, 0);

		BaseWorld world = null;
		if (GetGame())
			world = GetGame().GetWorld();
		if (!world)
			return false;

		return world.TracePosition(trace, CPRTraceObstructionCallback) < 0;
	}

	protected bool CPRTraceObstructionCallback(IEntity entity)
	{
		return !InventoryItemComponent.Cast(entity.FindComponent(InventoryItemComponent));
	}

	protected bool ApplySutureItemServer(notnull SCR_ChimeraCharacter patient, notnull IEntity medicEntity, notnull IEntity kit, int authorId)
	{
		MED82_SurgeryComponent surgery = MED82_SurgeryComponent.Cast(patient.FindComponent(MED82_SurgeryComponent));
		if (!surgery || !surgery.HasSevereInjury())
			return false;

		bool passedOutFromPain = false;
		if (!surgery.TrySutureSevereInjury(passedOutFromPain))
			return false;

		SCR_ConsumableItemComponent kitItem = SCR_ConsumableItemComponent.Cast(kit.FindComponent(SCR_ConsumableItemComponent));
		if (kitItem)
		{
			kitItem.MED82_SpawnLitterIfEnabled(patient);
			kitItem.ModeClear(EGadgetMode.IN_HAND);
		}

		if (!kit.IsDeleted())
			RplComponent.DeleteRplEntity(kit, false);

		ACE_Medical_MedicationComponent medComp = ACE_Medical_MedicationComponent.Cast(patient.FindComponent(ACE_Medical_MedicationComponent));
		if (passedOutFromPain)
		{
			if (authorId > 0)
				SCR_NotificationsComponent.SendToPlayer(authorId, ENotification.MED82_SUTURE_NO_LIDOCAINE_PASSOUT);
			if (medComp)
				medComp.AddLogEntry("#MED82-Log_SevereInjurySuturedNoLidocaine", authorId);
		}
		else
		{
			if (authorId > 0)
				SCR_NotificationsComponent.SendToPlayer(authorId, ENotification.MED82_SUTURE_SUCCESS);
			if (medComp)
				medComp.AddLogEntry("#MED82-Log_SevereInjurySutured", authorId);
		}

		return true;
	}

	protected bool ApplyChestItemServer(notnull SCR_ChimeraCharacter patient, notnull IEntity medicEntity, notnull IEntity item, int authorId, bool needleDecompression)
	{
		ACE_Medical_VitalsComponent vitals = ACE_Medical_VitalsComponent.Cast(patient.FindComponent(ACE_Medical_VitalsComponent));
		if (!vitals)
			return false;

		if (needleDecompression)
		{
			if (!vitals.HasTensionPneumothorax())
				return false;
		}
		else if (vitals.GetPneumothoraxScale() <= 0)
			return false;

		if (!ApplySpecificConsumableItem(patient, medicEntity, item, true))
			return false;

		ACE_Medical_MedicationComponent medComp = ACE_Medical_MedicationComponent.Cast(patient.FindComponent(ACE_Medical_MedicationComponent));
		if (medComp)
		{
			if (needleDecompression)
				medComp.AddLogEntry("Needle Chest Decompression Performed", authorId);
			else
				medComp.AddLogEntry("Chest Seal Applied", authorId);
		}

		return true;
	}

	static MED82_MonitorSyncComponent GetInstanceForMedic(IEntity medicEntity)
	{
		if (!medicEntity)
			return null;

		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (!playerMgr)
			return null;

		int playerId = playerMgr.GetPlayerIdFromControlledEntity(medicEntity);
		if (playerId <= 0)
			return null;

		PlayerController pc = playerMgr.GetPlayerController(playerId);
		if (!pc)
			return null;

		return MED82_MonitorSyncComponent.Cast(pc.FindComponent(MED82_MonitorSyncComponent));
	}

	void StartResetBoneFromWorldAction(notnull SCR_ChimeraCharacter patient, notnull IEntity medicEntity, ECharacterHitZoneGroup group)
	{
		if (!Replication.IsServer())
			return;

		SCR_CharacterControllerComponent patientCtrl = SCR_CharacterControllerComponent.Cast(patient.GetCharacterController());
		if (patientCtrl && patientCtrl.GetLifeState() == ECharacterLifeState.DEAD)
			return;

		int authorId = 0;
		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (playerMgr)
			authorId = playerMgr.GetPlayerIdFromControlledEntity(medicEntity);

		OnServerRequestResetBone(patient, medicEntity, group, authorId);
	}

	void StartAEDAttachPadsFromWorldAction(notnull SCR_ChimeraCharacter patient, notnull IEntity medicEntity)
	{
		if (!Replication.IsServer())
			return;

		SCR_CharacterControllerComponent patientCtrl = SCR_CharacterControllerComponent.Cast(patient.GetCharacterController());
		if (patientCtrl && patientCtrl.GetLifeState() == ECharacterLifeState.DEAD)
			return;

		int authorId = 0;
		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (playerMgr)
			authorId = playerMgr.GetPlayerIdFromControlledEntity(medicEntity);

		OnServerRequestAEDAttachPads(patient, medicEntity, authorId);
	}

	bool StartSternalIOFromWorldAction(notnull SCR_ChimeraCharacter patient, notnull IEntity medicEntity)
	{
		if (!Replication.IsServer() || patient == medicEntity)
			return false;

		SCR_CharacterControllerComponent patientCtrl = SCR_CharacterControllerComponent.Cast(patient.GetCharacterController());
		if (patientCtrl && patientCtrl.GetLifeState() == ECharacterLifeState.DEAD)
			return true;

		if (m_iTimedActionType != -1 || m_iPendingActionType != -1)
			return false;

		SCR_CharacterControllerComponent medicCtrl = SCR_CharacterControllerComponent.Cast(medicEntity.FindComponent(SCR_CharacterControllerComponent));
		if (medicCtrl && medicCtrl.IsUsingItem())
			return false;

		int authorId = 0;
		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (playerMgr)
			authorId = playerMgr.GetPlayerIdFromControlledEntity(medicEntity);

		return TryStartSternalIOHelperServer(patient, medicEntity, authorId);
	}

	bool StartSurgicalKitFromWorldAction(notnull SCR_ChimeraCharacter patient, notnull IEntity medicEntity)
	{
		if (!Replication.IsServer() || patient == medicEntity)
			return false;

		SCR_CharacterControllerComponent patientCtrl = SCR_CharacterControllerComponent.Cast(patient.GetCharacterController());
		if (patientCtrl && patientCtrl.GetLifeState() == ECharacterLifeState.DEAD)
			return true;

		if (m_iTimedActionType != -1 || m_iPendingActionType != -1)
			return false;

		SCR_CharacterControllerComponent medicCtrl = SCR_CharacterControllerComponent.Cast(medicEntity.FindComponent(SCR_CharacterControllerComponent));
		if (medicCtrl && medicCtrl.IsUsingItem())
			return false;

		int authorId = 0;
		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (playerMgr)
			authorId = playerMgr.GetPlayerIdFromControlledEntity(medicEntity);

		return TryStartSurgicalKitHelperServer(patient, medicEntity, authorId);
	}

	void StartAEDDetachPadsFromWorldAction(notnull SCR_ChimeraCharacter patient, notnull IEntity medicEntity)
	{
		if (!Replication.IsServer())
			return;

		SCR_CharacterControllerComponent patientCtrl = SCR_CharacterControllerComponent.Cast(patient.GetCharacterController());
		if (patientCtrl && patientCtrl.GetLifeState() == ECharacterLifeState.DEAD)
			return;

		int authorId = 0;
		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (playerMgr)
			authorId = playerMgr.GetPlayerIdFromControlledEntity(medicEntity);

		OnServerRequestAEDDetachPads(patient, medicEntity, authorId);
	}

	protected void ResolveAEDHelperForPatient(notnull SCR_ChimeraCharacter patient, out ACE_EAnimationHelperID helperId, out int placement)
	{
		helperId = ACE_EAnimationHelperID.MED82_AED_PADS;
		placement = MED82_HELPER_PLACEMENT_DEFAULT;
		int patientStance = GetConsciousPatientStance(patient);
		if (patientStance == ECharacterStance.STAND)
		{
			helperId = ACE_EAnimationHelperID.MED82_AED_PADS_STANDING;
			placement = MED82_HELPER_PLACEMENT_FRONT;
		}
		else if (patientStance == ECharacterStance.CROUCH)
		{
			helperId = ACE_EAnimationHelperID.MED82_AED_PADS_CROUCHED;
			placement = MED82_HELPER_PLACEMENT_FRONT_CROUCHED;
		}
	}

	protected void ResolveLimbHelperForPatient(notnull SCR_ChimeraCharacter patient, bool isLowerLimb, out ACE_EAnimationHelperID helperId, out int placement)
	{
		if (isLowerLimb)
		{
			helperId = ACE_EAnimationHelperID.MED82_BONE_RESET;
			placement = MED82_HELPER_PLACEMENT_DEFAULT;
			return;
		}

		helperId = ACE_EAnimationHelperID.MED82_ARM_RESET;
		placement = MED82_HELPER_PLACEMENT_SUPINE_ARM;
		int patientStance = GetConsciousPatientStance(patient);
		if (patientStance == ECharacterStance.STAND)
		{
			helperId = ACE_EAnimationHelperID.MED82_ARM_RESET_STANDING;
			placement = MED82_HELPER_PLACEMENT_STANDING_ARM;
		}
		else if (patientStance == ECharacterStance.CROUCH)
		{
			helperId = ACE_EAnimationHelperID.MED82_ARM_RESET_CROUCHED;
			placement = MED82_HELPER_PLACEMENT_CROUCHED_ARM;
		}
	}

	protected void OnServerRequestAEDDetachPads(notnull SCR_ChimeraCharacter patient, notnull IEntity medicEntity, int authorId)
	{
		if (m_iTimedActionType != -1 || m_iPendingActionType != -1)
			return;

		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(patient.FindComponent(MED82_CardiacComponent));
		if (!cardiacComp || !cardiacComp.AreAEDPadsAttached())
			return;

		ACE_EAnimationHelperID helperId;
		int placement;
		ResolveAEDHelperForPatient(patient, helperId, placement);

		if (TryStartTimedHelperActionServer(helperId, patient, medicEntity, MED82_EMenuActionType.AED_DETACH_PADS, ECharacterHitZoneGroup.UPPERTORSO, authorId, null, false, placement, 2.5))
			return;

		CompleteAEDDetachPadsServer(patient, medicEntity, authorId);
	}

	protected void CompleteAEDDetachPadsServer(notnull SCR_ChimeraCharacter patient, IEntity medicEntity, int authorId)
	{
		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(patient.FindComponent(MED82_CardiacComponent));
		if (!cardiacComp || !cardiacComp.AreAEDPadsAttached())
			return;

		if (!cardiacComp.SetAEDPadsAttached(false))
			return;

		if (authorId > 0)
			SCR_NotificationsComponent.SendToPlayer(authorId, ENotification.MED82_AED_PADS_DETACHED);

		ACE_Medical_MedicationComponent medComp = ACE_Medical_MedicationComponent.Cast(patient.FindComponent(ACE_Medical_MedicationComponent));
		if (medComp)
			medComp.AddLogEntry("AED Pads Removed", authorId);

		ServerPushSnapshotTick();
	}

	protected void OnServerRequestAEDAnalyze(notnull SCR_ChimeraCharacter patient, notnull IEntity medicEntity, int authorId)
	{
		if (m_iTimedActionType != -1 || m_iPendingActionType != -1)
			return;

		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(patient.FindComponent(MED82_CardiacComponent));
		if (!cardiacComp || !cardiacComp.AreAEDPadsAttached() || !MED82_AEDComponent.HasAEDInInventory(medicEntity))
			return;

		ACE_EAnimationHelperID helperId;
		int placement;
		ResolveAEDHelperForPatient(patient, helperId, placement);

		if (TryStartTimedHelperActionServer(helperId, patient, medicEntity, MED82_EMenuActionType.AED_ANALYZE, ECharacterHitZoneGroup.UPPERTORSO, authorId, null, false, placement, 1.5))
			return;

		CompleteAEDAnalyzeServer(patient, medicEntity, authorId);
	}

	protected void CompleteAEDAnalyzeServer(notnull SCR_ChimeraCharacter patient, IEntity medicEntity, int authorId)
	{
		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(patient.FindComponent(MED82_CardiacComponent));
		if (!cardiacComp || !cardiacComp.AreAEDPadsAttached() || !medicEntity || !MED82_AEDComponent.HasAEDInInventory(medicEntity))
			return;

		cardiacComp.UpdateRhythmFromVitals();

		ACE_Medical_MedicationComponent medComp = ACE_Medical_MedicationComponent.Cast(patient.FindComponent(ACE_Medical_MedicationComponent));
		if (medComp)
			medComp.AddLogEntry("AED Rhythm Analyzed", authorId);

		ServerPushSnapshotTick();
	}

	protected void OnServerRequestAEDChargeAction(notnull SCR_ChimeraCharacter patient, notnull IEntity medicEntity, int authorId)
	{
		if (m_iTimedActionType != -1 || m_iPendingActionType != -1)
			return;

		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(patient.FindComponent(MED82_CardiacComponent));
		if (!cardiacComp || !cardiacComp.AreAEDPadsAttached() || !MED82_AEDComponent.HasAEDInInventory(medicEntity) || !cardiacComp.IsShockOffCooldown())
			return;

		if (cardiacComp.IsAEDCharged())
		{
			OnServerRequestAEDShockAction(patient, medicEntity, authorId);
			return;
		}

		if (cardiacComp.IsAEDCharging())
			return;

		if (cardiacComp.StartAEDCharging())
		{
			ACE_Medical_MedicationComponent medComp = ACE_Medical_MedicationComponent.Cast(patient.FindComponent(ACE_Medical_MedicationComponent));
			if (medComp)
				medComp.AddLogEntry("AED Charging...", authorId);
			ServerPushSnapshotTick();
		}
	}

	protected void OnServerRequestAEDShockAction(notnull SCR_ChimeraCharacter patient, notnull IEntity medicEntity, int authorId)
	{
		if (m_iTimedActionType != -1 || m_iPendingActionType != -1)
			return;

		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(patient.FindComponent(MED82_CardiacComponent));
		if (!cardiacComp || !cardiacComp.AreAEDPadsAttached() || !MED82_AEDComponent.HasAEDInInventory(medicEntity) || !cardiacComp.IsShockOffCooldown())
			return;

		ACE_EAnimationHelperID helperId;
		int placement;
		ResolveAEDHelperForPatient(patient, helperId, placement);

		if (TryStartTimedHelperActionServer(helperId, patient, medicEntity, MED82_EMenuActionType.AED_SHOCK, ECharacterHitZoneGroup.UPPERTORSO, authorId, null, false, placement, 1.5))
			return;

		CompleteAEDShockServer(patient, medicEntity, authorId);
	}

	protected void CompleteAEDShockServer(notnull SCR_ChimeraCharacter patient, IEntity medicEntity, int authorId)
	{
		OnServerRequestAEDShock(patient, medicEntity, authorId);
		ServerPushSnapshotTick();
	}

	protected void OnServerRequestResetBone(notnull SCR_ChimeraCharacter patient, notnull IEntity medicEntity, ECharacterHitZoneGroup group, int authorId)
	{
		if (!IsLimbGroup(group))
			return;

		if (m_iTimedActionType != -1 || m_iPendingActionType != -1)
			return;

		MED82_SurgeryComponent surgery = MED82_SurgeryComponent.Cast(patient.FindComponent(MED82_SurgeryComponent));
		if (!surgery || !surgery.HasBrokenBoneOnLimb(group))
			return;

		bool isLowerLimb = (group == ECharacterHitZoneGroup.LEFTLEG || group == ECharacterHitZoneGroup.RIGHTLEG);
		ACE_EAnimationHelperID helperId = ACE_EAnimationHelperID.MED82_BONE_RESET;
		int placement = MED82_HELPER_PLACEMENT_DEFAULT;
		if (!isLowerLimb)
		{

			helperId = ACE_EAnimationHelperID.MED82_ARM_RESET;
			placement = MED82_HELPER_PLACEMENT_SUPINE_ARM;
			int patientStance = GetConsciousPatientStance(patient);
			if (patientStance == ECharacterStance.STAND)
			{
				helperId = ACE_EAnimationHelperID.MED82_ARM_RESET_STANDING;
				placement = MED82_HELPER_PLACEMENT_STANDING_ARM;
			}
			else if (patientStance == ECharacterStance.CROUCH)
			{
				helperId = ACE_EAnimationHelperID.MED82_ARM_RESET_CROUCHED;
				placement = MED82_HELPER_PLACEMENT_CROUCHED_ARM;
			}
		}

		if (TryStartTimedHelperActionServer(helperId, patient, medicEntity, MED82_EMenuActionType.RESET_BROKEN_BONE, group, authorId, null, isLowerLimb, placement))
			return;

		CompleteResetBoneServer(patient, medicEntity, group, authorId);
	}

	protected void CompleteResetBoneServer(notnull SCR_ChimeraCharacter patient, IEntity medicEntity, ECharacterHitZoneGroup group, int authorId)
	{
		MED82_SurgeryComponent surgery = MED82_SurgeryComponent.Cast(patient.FindComponent(MED82_SurgeryComponent));
		if (!surgery || !surgery.HasBrokenBoneOnLimb(group))
			return;

		if (!surgery.TryResetBrokenBone(group))
			return;

		if (authorId > 0)
			SCR_NotificationsComponent.SendToPlayer(authorId, ENotification.MED82_BONE_RESET);

		ACE_Medical_MedicationComponent medComp = ACE_Medical_MedicationComponent.Cast(patient.FindComponent(ACE_Medical_MedicationComponent));
		if (medComp)
			medComp.AddLogEntry("#MED82-Log_BoneReset", authorId);

		ServerPushSnapshotTick();
	}

	protected void OnServerRequestAEDAttachPads(notnull SCR_ChimeraCharacter patient, notnull IEntity medicEntity, int authorId)
	{
		if (m_iTimedActionType != -1 || m_iPendingActionType != -1)
			return;

		RplId patientId = Replication.FindItemId(patient);
		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(patient.FindComponent(MED82_CardiacComponent));
		if (!cardiacComp || cardiacComp.AreAEDPadsAttached() || cardiacComp.IsAEDDeployedOnly() || !MED82_AEDComponent.HasAvailableAEDInInventory(medicEntity, patientId))
			return;

		ACE_EAnimationHelperID helperId = ACE_EAnimationHelperID.MED82_AED_PADS;
		int placement = MED82_HELPER_PLACEMENT_DEFAULT;
		int patientStance = GetConsciousPatientStance(patient);
		if (patientStance == ECharacterStance.STAND)
		{
			helperId = ACE_EAnimationHelperID.MED82_AED_PADS_STANDING;
			placement = MED82_HELPER_PLACEMENT_FRONT;
		}
		else if (patientStance == ECharacterStance.CROUCH)
		{
			helperId = ACE_EAnimationHelperID.MED82_AED_PADS_CROUCHED;
			placement = MED82_HELPER_PLACEMENT_FRONT_CROUCHED;
		}

		if (TryStartTimedHelperActionServer(helperId, patient, medicEntity, MED82_EMenuActionType.AED_ATTACH_PADS, ECharacterHitZoneGroup.UPPERTORSO, authorId, null, false, placement))
			return;

		CompleteAEDAttachPadsServer(patient, medicEntity, authorId);
	}

	protected void CompleteAEDAttachPadsServer(notnull SCR_ChimeraCharacter patient, IEntity medicEntity, int authorId)
	{
		RplId patientId = Replication.FindItemId(patient);
		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(patient.FindComponent(MED82_CardiacComponent));
		MED82_AEDComponent aedComp = MED82_AEDComponent.FindAvailableAEDInInventory(medicEntity, patientId);
		if (!cardiacComp || cardiacComp.AreAEDPadsAttached() || !aedComp)
		{
			if (cardiacComp && !cardiacComp.AreAEDPadsAttached())
				cardiacComp.SetAEDDeployedOnly(false);
			return;
		}

		if (!cardiacComp.SetAEDPadsAttached(true))
		{
			cardiacComp.SetAEDDeployedOnly(false);
			return;
		}

		aedComp.BindToPatient(patientId);
		cardiacComp.SetBoundAED(aedComp);

		if (authorId > 0)
			SCR_NotificationsComponent.SendToPlayer(authorId, ENotification.MED82_AED_PADS_ATTACHED);

		ACE_Medical_MedicationComponent medComp = ACE_Medical_MedicationComponent.Cast(patient.FindComponent(ACE_Medical_MedicationComponent));
		if (medComp)
			medComp.AddLogEntry("#MED82-Log_AEDPadsAttached", authorId);

		ServerPushSnapshotTick();
	}

	protected void StartAEDBandagePhaseServer(notnull SCR_ChimeraCharacter patient, notnull IEntity medicEntity, int authorId)
	{
		RplId patientId = Replication.FindItemId(patient);
		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(patient.FindComponent(MED82_CardiacComponent));
		MED82_AEDComponent aedComp = MED82_AEDComponent.FindAvailableAEDInInventory(medicEntity, patientId);
		if (!cardiacComp || cardiacComp.AreAEDPadsAttached() || cardiacComp.IsAEDDeployedOnly() || !aedComp)
			return;

		SCR_CharacterControllerComponent medicCtrl = SCR_CharacterControllerComponent.Cast(medicEntity.FindComponent(SCR_CharacterControllerComponent));
		if (!medicCtrl || !patientId.IsValid())
		{
			CompleteAEDAttachPadsServer(patient, medicEntity, authorId);
			return;
		}

		if (m_iPendingActionType != -1)
			ClearPendingServerAction();

		// Keep the open AED visible on the ground beside the patient across Phase 1 exit -> Phase 2 bandage anim
		cardiacComp.SetAEDDeployedOnly(true);
		aedComp.BindToPatient(patientId);
		cardiacComp.SetBoundAED(aedComp);

		m_PendingPatientId = patientId;
		m_PendingItemId = RplId.Invalid();
		m_iPendingActionType = MED82_EMenuActionType.AED_ATTACH_PADS;
		m_ePendingBodyPart = ECharacterHitZoneGroup.UPPERTORSO;
		m_iPendingAuthorId = authorId;
		m_PendingMedicCtrl = medicCtrl;
		m_fPendingStartWorldTime = GetServerWorldTimeMs();

		medicCtrl.m_OnItemUseFinishedInvoker.Insert(OnServerItemUseFinished);

		ScriptCallQueue callQueue = null;
		if (GetGame())
			callQueue = GetGame().GetCallqueue();
		if (callQueue)
		{
			callQueue.Remove(OnServerPendingActionTimeout);
			callQueue.CallLater(OnServerPendingActionTimeout, 12000, false);
		}

		Rpc(RpcDo_StartAEDBandageAnim, patientId);
		ServerPushSnapshotTick();
	}

	protected bool TryStartSternalIOHelperServer(notnull SCR_ChimeraCharacter patient, notnull IEntity medicEntity, int authorId)
	{
		IEntity item = FindConsumableInInventory(medicEntity, SCR_EConsumableType.MED82_IO_FAST1);
		if (!item)
			return false;

		if (!CanStartConsumableActionServer(patient, medicEntity, item, MED82_EMenuActionType.ESTABLISH_IO, ECharacterHitZoneGroup.UPPERTORSO))
			return false;

		return TryStartTimedHelperActionServer(ACE_EAnimationHelperID.MED82_STERNAL_IO, patient, medicEntity, MED82_EMenuActionType.ESTABLISH_IO, ECharacterHitZoneGroup.UPPERTORSO, authorId, item, false, MED82_HELPER_PLACEMENT_DEFAULT);
	}

	protected bool TryStartSurgicalKitHelperServer(notnull SCR_ChimeraCharacter patient, notnull IEntity medicEntity, int authorId)
	{
		IEntity item = FindConsumableInInventory(medicEntity, SCR_EConsumableType.MED82_SURGICAL_KIT);
		if (!item)
			return false;

		if (!CanStartConsumableActionServer(patient, medicEntity, item, MED82_EMenuActionType.SUTURE_SEVERE, ECharacterHitZoneGroup.UPPERTORSO))
			return false;

		return TryStartTimedHelperActionServer(ACE_EAnimationHelperID.MED82_SURGICAL_KIT, patient, medicEntity, MED82_EMenuActionType.SUTURE_SEVERE, ECharacterHitZoneGroup.UPPERTORSO, authorId, item, false, MED82_HELPER_PLACEMENT_DEFAULT);
	}

	protected bool TryStartTimedHelperActionServer(ACE_EAnimationHelperID helperId, notnull SCR_ChimeraCharacter patient, notnull IEntity medicEntity, int actionType, ECharacterHitZoneGroup group, int authorId, IEntity item, bool isLowerLimb, int placement, float durationOverride = 0.0)
	{
		if (medicEntity == patient)
			return false;

		SCR_ChimeraCharacter medicChar = SCR_ChimeraCharacter.Cast(medicEntity);
		if (!medicChar || patient.IsInVehicle() || medicChar.IsInVehicle())
			return false;

		if (ACE_AnimationTools.GetHelperCompartment(medicChar))
			return false;

		vector transform[4];
		if (placement == MED82_HELPER_PLACEMENT_DEFAULT)
			GetTreatmentEntryTransform(transform, patient, medicChar, isLowerLimb);
		else
			GetStanceTreatmentEntryTransform(transform, patient, medicChar, group, placement);

		if (IsCPRPositionObstructed(transform, medicChar))
			return false;

		MED82_TimedAnimationHelperCompartment helper = MED82_TimedAnimationHelperCompartment.Cast(ACE_AnimationTools.AnimateWithHelperCompartment(helperId, medicChar, transform));
		if (!helper)
			helper = SpawnMED82HelperFallback(helperId, medicChar, transform);
		if (!helper)
			return false;

		if (durationOverride > 0.0)
			helper.SetDurationSeconds(durationOverride);

		if (actionType == MED82_EMenuActionType.AED_ANALYZE
			|| actionType == MED82_EMenuActionType.AED_SHOCK
			|| actionType == MED82_EMenuActionType.AED_DETACH_PADS)
		{
			helper.SetSuppressGroundProp(true);
		}
		else if (actionType == MED82_EMenuActionType.AED_ATTACH_PADS)
		{
			MED82_CardiacComponent aedCardiac = MED82_CardiacComponent.Cast(patient.FindComponent(MED82_CardiacComponent));
			if (aedCardiac && aedCardiac.HasAEDDeployedVisual())
				helper.SetSuppressGroundProp(true);
		}

		m_pActiveTimedHelper = helper;
		m_TimedPatientId = Replication.FindItemId(patient);
		if (item)
			m_TimedItemId = GetEntityRplId(item);
		else
			m_TimedItemId = RplId.Invalid();
		m_iTimedActionType = actionType;
		m_eTimedBodyPart = group;
		m_iTimedAuthorId = authorId;

		helper.GetOnCompleted().Insert(OnServerTimedHelperCompleted);
		helper.GetOnTerminated().Insert(OnServerTimedHelperTerminated);
		return true;
	}


	protected ResourceName ResolveMED82HelperPrefab(ACE_EAnimationHelperID helperId)
	{
		switch (helperId)
		{
			case ACE_EAnimationHelperID.MED82_BONE_RESET:
				return "{6EF5C10000000201}Prefabs/Helpers/MED82_BoneResetHelperCompartment.et";
			case ACE_EAnimationHelperID.MED82_AED_PADS:
				return "{6EF5C10000000202}Prefabs/Helpers/MED82_AEDPadsHelperCompartment.et";
			case ACE_EAnimationHelperID.MED82_STERNAL_IO:
				return "{6EF5C10000000203}Prefabs/Helpers/MED82_SternalIOHelperCompartment.et";
			case ACE_EAnimationHelperID.MED82_ARM_RESET:
				return "{6EF5C10000000204}Prefabs/Helpers/MED82_ArmResetHelperCompartment.et";
			case ACE_EAnimationHelperID.MED82_ARM_RESET_STANDING:
				return "{6EF5C10000000205}Prefabs/Helpers/MED82_ArmResetStandingHelperCompartment.et";
			case ACE_EAnimationHelperID.MED82_ARM_RESET_CROUCHED:
				return "{6EF5C10000000206}Prefabs/Helpers/MED82_ArmResetCrouchedHelperCompartment.et";
			case ACE_EAnimationHelperID.MED82_AED_PADS_STANDING:
				return "{6EF5C10000000207}Prefabs/Helpers/MED82_AEDPadsStandingHelperCompartment.et";
			case ACE_EAnimationHelperID.MED82_AED_PADS_CROUCHED:
				return "{6EF5C10000000208}Prefabs/Helpers/MED82_AEDPadsCrouchedHelperCompartment.et";
			case ACE_EAnimationHelperID.MED82_SURGICAL_KIT:
				return "{6EF5C10000000209}Prefabs/Helpers/MED82_SurgicalKitHelperCompartment.et";
		}
		return "";
	}

	protected MED82_TimedAnimationHelperCompartment SpawnMED82HelperFallback(ACE_EAnimationHelperID helperId, notnull SCR_ChimeraCharacter medicChar, vector transform[4])
	{
		SCR_CompartmentAccessComponent compartmentAccess = SCR_CompartmentAccessComponent.Cast(medicChar.FindComponent(SCR_CompartmentAccessComponent));
		if (!compartmentAccess || compartmentAccess.ACE_IsGettingIn())
			return null;

		ResourceName prefabName = ResolveMED82HelperPrefab(helperId);
		if (prefabName.IsEmpty())
			return null;

		Resource res = Resource.Load(prefabName);
		if (!res || !res.IsValid())
			return null;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		params.Transform = transform;

		MED82_TimedAnimationHelperCompartment helper = MED82_TimedAnimationHelperCompartment.Cast(GetGame().SpawnEntityPrefab(res, GetGame().GetWorld(), params));
		if (!helper)
			return null;

		helper.Init(medicChar);
		return helper;
	}

	protected void GetTreatmentEntryTransform(out vector transform[4], IEntity patient, IEntity medic, bool isLowerLimb)
	{
		vector medicPos = medic.GetOrigin();
		SCR_ChimeraCharacter patientChar = SCR_ChimeraCharacter.Cast(patient);
		if (patientChar)
		{
			int stance = GetConsciousPatientStance(patientChar);
			if (stance == ECharacterStance.STAND || stance == ECharacterStance.CROUCH)
			{
				vector patientOrigin = patient.GetOrigin();
				vector fromPatient = Vector(medicPos[0] - patientOrigin[0], 0, medicPos[2] - patientOrigin[2]);
				if (fromPatient.LengthSq() < 0.01)
				{
					patient.GetWorldTransform(transform);
					fromPatient = Vector(transform[2][0], 0, transform[2][2]);
				}
				fromPatient.Normalize();
				vector spotPos = patientOrigin + fromPatient * 0.75;
				Math3D.DirectionAndUpMatrix(-fromPatient, vector.Up, transform);
				transform[3] = spotPos;
				return;
			}
		}

		vector bestTransform[4];
		float bestDistSq = float.MAX;
		float axialOffset = 0.25;
		if (isLowerLimb)
			axialOffset = -0.55;

		for (int i = 0; i < 2; i++)
		{
			patient.GetWorldTransform(transform);
			vector angles = Math3D.MatrixToAngles(transform);
			if (i == 0)
				angles[0] = angles[0] + 90;
			else
				angles[0] = angles[0] - 90;

			Math3D.AnglesToMatrix(angles, transform);

			vector offset = Vector(-axialOffset, 0, -0.75);
			if (i == 1)
				offset = Vector(axialOffset, 0, -0.75);

			transform[3] = transform[3] + offset.Multiply3(transform);

			float distSq = vector.DistanceSqXZ(medicPos, transform[3]);
			if (distSq < bestDistSq)
			{
				bestDistSq = distSq;
				bestTransform = transform;
			}
		}

		transform = bestTransform;
	}

	protected static const int MED82_HELPER_PLACEMENT_DEFAULT = 0;
	protected static const int MED82_HELPER_PLACEMENT_SUPINE_ARM = 1;
	protected static const int MED82_HELPER_PLACEMENT_STANDING_ARM = 2;
	protected static const int MED82_HELPER_PLACEMENT_CROUCHED_ARM = 3;
	protected static const int MED82_HELPER_PLACEMENT_FRONT = 4;
	protected static const int MED82_HELPER_PLACEMENT_FRONT_CROUCHED = 5;

	protected int GetConsciousPatientStance(notnull SCR_ChimeraCharacter patient)
	{
		SCR_CharacterControllerComponent patientCtrl = SCR_CharacterControllerComponent.Cast(patient.GetCharacterController());
		if (!patientCtrl || patientCtrl.GetLifeState() != ECharacterLifeState.ALIVE || patientCtrl.IsUnconscious())
			return -1;

		return patientCtrl.GetStance();
	}

	protected void GetStanceTreatmentEntryTransform(out vector transform[4], notnull IEntity patient, notnull IEntity medic, ECharacterHitZoneGroup group, int placement)
	{
		if (placement == MED82_HELPER_PLACEMENT_SUPINE_ARM)
		{

			patient.GetWorldTransform(transform);
			vector sideAngles = Math3D.MatrixToAngles(transform);
			vector sideOffset = Vector(-0.3, 0, -0.8);
			if (group == ECharacterHitZoneGroup.RIGHTARM)
				sideAngles[0] = sideAngles[0] - 90;
			else
				sideAngles[0] = sideAngles[0] + 90;

			if (group == ECharacterHitZoneGroup.RIGHTARM)
				sideOffset = Vector(0.3, 0, -0.8);

			Math3D.AnglesToMatrix(sideAngles, transform);
			transform[3] = transform[3] + sideOffset.Multiply3(transform);
			return;
		}

		float rightOffset = 0;
		float frontOffset = 0.72;

		if (placement == MED82_HELPER_PLACEMENT_FRONT_CROUCHED)
		{
			rightOffset = -0.24;
			frontOffset = 0.84;
		}

		if (placement == MED82_HELPER_PLACEMENT_STANDING_ARM)
		{
			rightOffset = 0.52;
			frontOffset = 0.17;
		}
		else if (placement == MED82_HELPER_PLACEMENT_CROUCHED_ARM)
		{
			rightOffset = 0.40;
			frontOffset = 0.36;
		}

		if ((placement == MED82_HELPER_PLACEMENT_STANDING_ARM || placement == MED82_HELPER_PLACEMENT_CROUCHED_ARM) && group == ECharacterHitZoneGroup.LEFTARM)
			rightOffset = -rightOffset;

		patient.GetWorldTransform(transform);
		vector patientRight = transform[0];
		vector patientForward = transform[2];
		vector origin = transform[3];
		vector spotPos = origin + patientRight * rightOffset + patientForward * frontOffset;

		vector toMedicXZ = Vector(spotPos[0] - origin[0], 0, spotPos[2] - origin[2]);
		if (toMedicXZ.LengthSq() < 0.01)
			toMedicXZ = Vector(patientForward[0], 0, patientForward[2]);
		toMedicXZ.Normalize();

		Math3D.DirectionAndUpMatrix(-toMedicXZ, vector.Up, transform);
		transform[3] = spotPos;
	}

	protected void OnServerTimedHelperCompleted()
	{
		if (!Replication.IsServer() || m_iTimedActionType == -1)
			return;

		int actionType = m_iTimedActionType;
		ECharacterHitZoneGroup group = m_eTimedBodyPart;
		int authorId = m_iTimedAuthorId;
		RplId patientId = m_TimedPatientId;
		ClearTimedHelperActionServer();

		PlayerController ownerPC = PlayerController.Cast(GetOwner());
		if (!ownerPC)
			return;

		IEntity medicEntity = ownerPC.GetControlledEntity();
		SCR_ChimeraCharacter patient = SCR_ChimeraCharacter.Cast(Replication.FindItem(patientId));
		if (!medicEntity || !patient)
			return;

		SCR_CharacterControllerComponent patientCtrl = SCR_CharacterControllerComponent.Cast(patient.GetCharacterController());
		if (patientCtrl && patientCtrl.GetLifeState() == ECharacterLifeState.DEAD)
			return;

		if (patient.IsInVehicle())
			return;

		if (medicEntity != patient && vector.DistanceSq(medicEntity.GetOrigin(), patient.GetOrigin()) > MAX_MONITOR_DISTANCE_SQ)
			return;

		if (actionType == MED82_EMenuActionType.RESET_BROKEN_BONE)
		{
			CompleteResetBoneServer(patient, medicEntity, group, authorId);
		}
		else if (actionType == MED82_EMenuActionType.AED_ATTACH_PADS)
		{
			StartAEDBandagePhaseServer(patient, medicEntity, authorId);
		}
		else if (actionType == MED82_EMenuActionType.ESTABLISH_IO)
		{
			IEntity item = FindConsumableInInventory(medicEntity, SCR_EConsumableType.MED82_IO_FAST1);

			if (item && !item.IsDeleted())
			{
				ExecuteConsumableActionServer(patient, medicEntity, item, MED82_EMenuActionType.ESTABLISH_IO, ECharacterHitZoneGroup.UPPERTORSO, authorId);
				ServerPushSnapshotTick();
			}
		}
		else if (actionType == MED82_EMenuActionType.SUTURE_SEVERE)
		{
			IEntity item = FindConsumableInInventory(medicEntity, SCR_EConsumableType.MED82_SURGICAL_KIT);

			if (item && !item.IsDeleted())
			{
				ExecuteConsumableActionServer(patient, medicEntity, item, MED82_EMenuActionType.SUTURE_SEVERE, ECharacterHitZoneGroup.UPPERTORSO, authorId);
				ServerPushSnapshotTick();
			}
		}
		else if (actionType == MED82_EMenuActionType.AED_DETACH_PADS)
		{
			CompleteAEDDetachPadsServer(patient, medicEntity, authorId);
		}
		else if (actionType == MED82_EMenuActionType.AED_ANALYZE)
		{
			CompleteAEDAnalyzeServer(patient, medicEntity, authorId);
		}
		else if (actionType == MED82_EMenuActionType.AED_SHOCK)
		{
			CompleteAEDShockServer(patient, medicEntity, authorId);
		}
		else if (actionType == MED82_EMenuActionType.TOURNIQUET_REMOVE)
		{
			CompleteRemoveTourniquetServer(patient, medicEntity, group, authorId);
		}
	}

	protected void OnServerTimedHelperTerminated()
	{
		ClearTimedHelperActionServer();
	}

	protected void ClearTimedHelperActionServer()
	{
		if (m_pActiveTimedHelper)
		{
			m_pActiveTimedHelper.GetOnCompleted().Remove(OnServerTimedHelperCompleted);
			m_pActiveTimedHelper.GetOnTerminated().Remove(OnServerTimedHelperTerminated);
			m_pActiveTimedHelper = null;
		}

		m_TimedPatientId = RplId.Invalid();
		m_TimedItemId = RplId.Invalid();
		m_iTimedActionType = -1;
		m_eTimedBodyPart = ECharacterHitZoneGroup.VIRTUAL;
		m_iTimedAuthorId = 0;
	}

	protected void OnServerRequestAEDShock(notnull SCR_ChimeraCharacter patient, IEntity medicEntity, int authorId)
	{
		ACE_Medical_MedicationComponent medComp = ACE_Medical_MedicationComponent.Cast(patient.FindComponent(ACE_Medical_MedicationComponent));
		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(patient.FindComponent(MED82_CardiacComponent));
		if (!cardiacComp)
		{
			if (medComp)
				medComp.AddLogEntry("AED Shock Delivered", authorId);
			return;
		}

		if (!medicEntity || !MED82_AEDComponent.HasAEDInInventory(medicEntity))
			return;

		MED82_EShockResult result = cardiacComp.TryDeliverShock(medicEntity);
		if (!medComp)
			return;

		switch (result)
		{
			case MED82_EShockResult.ROSC:
				medComp.AddLogEntry("#MED82-Log_AEDShockROSC", authorId);
				break;
			case MED82_EShockResult.SHOCK_NO_ROSC:
			case MED82_EShockResult.INDUCED_VF:
				medComp.AddLogEntry("#MED82-Log_AEDShockDelivered", authorId);
				break;
		}
	}

	override protected void OnDelete(IEntity owner)
	{
		if (m_pActiveTimedHelper)
			m_pActiveTimedHelper.ForceTerminateOnOwnerDelete();
		ClearTimedHelperActionServer();
		ClearPendingServerAction();
		StopLocalEquipPoll();
		StopServerPolling();

		if (GetGame())
		{
			ScriptCallQueue callQueue = GetGame().GetCallqueue();
			if (callQueue)
				callQueue.Remove(ClearMenuManagedDeferred);
		}

		super.OnDelete(owner);
	}
}
