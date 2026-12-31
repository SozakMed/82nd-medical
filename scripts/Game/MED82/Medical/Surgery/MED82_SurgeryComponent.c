// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

enum MED82_EBrokenLimb
{
	NONE = 0,
	LEFT_ARM = 1,
	RIGHT_ARM = 2,
	LEFT_LEG = 4,
	RIGHT_LEG = 8
}

sealed class MED82_SurgeryComponentClass : ScriptComponentClass
{
}

sealed class MED82_SurgeryComponent : ScriptComponent
{
	protected static const float DEFAULT_SEVERE_INJURY_BLEED_PCT_PER_MIN = 1.0;
	protected static const float DEFAULT_BROKEN_BONE_BLEED_PCT_PER_MIN = 1.0;
	protected static const float DEFAULT_BROKEN_BONE_PAIN_RATE_PCT_PER_SEC = 0.25;
	protected static const float DEFAULT_PAIN_PASSOUT_THRESHOLD_PCT = 80.0;
	protected static const float DEFAULT_SEVERE_INJURY_DAMAGE_THRESHOLD = 35.0;
	protected static const float DEFAULT_BROKEN_BONE_DAMAGE_THRESHOLD = 30.0;
	protected static const float ACE_PAIN_FULL_REGEN_TIME_S = 900.0;

	[RplProp()]
	protected bool m_bHasSevereInjury = false;

	[RplProp()]
	protected int m_iBrokenLimbsMask = 0;

	override protected void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);

		if (!owner)
			return;

		BaseWorld baseWorld = owner.GetWorld();
		if (!baseWorld || baseWorld.IsEditMode())
			return;

		if (!Replication.IsServer())
			return;

		ChimeraWorld world = ChimeraWorld.CastFrom(baseWorld);
		if (world)
		{
			MED82_SurgerySystem surgerySystem = MED82_SurgerySystem.GetInstance(world);
			if (surgerySystem)
				surgerySystem.Register(this);
		}

		SCR_CharacterControllerComponent charController = SCR_CharacterControllerComponent.Cast(owner.FindComponent(SCR_CharacterControllerComponent));
		if (charController)
			charController.m_OnLifeStateChanged.Insert(OnLifeStateChanged);
	}

	override protected void OnDelete(IEntity owner)
	{
		if (Replication.IsServer() && owner)
		{
			SCR_CharacterControllerComponent charController = SCR_CharacterControllerComponent.Cast(owner.FindComponent(SCR_CharacterControllerComponent));
			if (charController)
				charController.m_OnLifeStateChanged.Remove(OnLifeStateChanged);

			ChimeraWorld world = ChimeraWorld.CastFrom(owner.GetWorld());
			if (world)
			{
				MED82_SurgerySystem surgerySystem = MED82_SurgerySystem.GetInstance(world);
				if (surgerySystem)
					surgerySystem.Unregister(this);
			}
		}

		super.OnDelete(owner);
	}

	protected void OnLifeStateChanged(ECharacterLifeState previousLifeState, ECharacterLifeState newLifeState)
	{
		if (!Replication.IsServer())
			return;

		if (newLifeState == ECharacterLifeState.DEAD)
			ResetSurgeryState();
	}

	static int HitZoneGroupToBrokenLimbFlag(ECharacterHitZoneGroup group)
	{
		switch (group)
		{
			case ECharacterHitZoneGroup.LEFTARM:
				return MED82_EBrokenLimb.LEFT_ARM;
			case ECharacterHitZoneGroup.RIGHTARM:
				return MED82_EBrokenLimb.RIGHT_ARM;
			case ECharacterHitZoneGroup.LEFTLEG:
				return MED82_EBrokenLimb.LEFT_LEG;
			case ECharacterHitZoneGroup.RIGHTLEG:
				return MED82_EBrokenLimb.RIGHT_LEG;
		}

		return MED82_EBrokenLimb.NONE;
	}

	bool HasSevereInjury()
	{
		return m_bHasSevereInjury;
	}

	void SetHasSevereInjury(bool state)
	{
		if (!Replication.IsServer())
			return;

		if (m_bHasSevereInjury == state)
			return;

		m_bHasSevereInjury = state;
		Replication.BumpMe();
	}

	bool HasAnyBrokenBone()
	{
		return m_iBrokenLimbsMask != 0;
	}

	int GetBrokenLimbsMask()
	{
		return m_iBrokenLimbsMask;
	}

	bool HasBrokenBoneOnLimb(ECharacterHitZoneGroup group)
	{
		int flag = HitZoneGroupToBrokenLimbFlag(group);
		if (flag == 0)
			return false;

		return (m_iBrokenLimbsMask & flag) != 0;
	}

	void SetBrokenBoneOnLimb(ECharacterHitZoneGroup group, bool broken)
	{
		if (!Replication.IsServer())
			return;

		int flag = HitZoneGroupToBrokenLimbFlag(group);
		if (flag == 0)
			return;

		int nextMask = m_iBrokenLimbsMask;
		if (broken)
			nextMask = nextMask | flag;
		else
			nextMask = nextMask & ~flag;

		if (nextMask == m_iBrokenLimbsMask)
			return;

		m_iBrokenLimbsMask = nextMask;
		Replication.BumpMe();
	}

	bool HasActiveLidocaine()
	{
		IEntity owner = GetOwner();
		if (!owner)
			return false;

		ACE_Medical_MedicationComponent medComp = ACE_Medical_MedicationComponent.Cast(owner.FindComponent(ACE_Medical_MedicationComponent));
		if (!medComp)
			return false;

		array<ACE_Medical_EDrugType> drugs;
		array<ref array<ref ACE_Medical_Dose>> allDoses;
		medComp.GetMedications(drugs, allDoses);
		if (!drugs || !allDoses)
			return false;

		int idx = drugs.Find(ACE_Medical_EDrugType.MED82_LIDOCAINE);
		if (idx < 0 || idx >= allDoses.Count())
			return false;

		array<ref ACE_Medical_Dose> doses = allDoses[idx];
		if (!doses || doses.IsEmpty())
			return false;

		foreach (ACE_Medical_Dose dose : doses)
		{
			if (dose && !dose.IsExpired())
				return true;
		}

		return false;
	}

	void OnTraumaDamageServer(EDamageType dmgType, ECharacterHitZoneGroup hzGroup, float damageValue)
	{
		if (!Replication.IsServer() || damageValue <= 0.0)
			return;

		IEntity owner = GetOwner();
		if (owner)
		{
			SCR_CharacterControllerComponent ownerCtrl = SCR_CharacterControllerComponent.Cast(owner.FindComponent(SCR_CharacterControllerComponent));
			if (ownerCtrl && ownerCtrl.GetLifeState() == ECharacterLifeState.DEAD)
				return;
		}

		if (!MED82_Settings.m_bEnableSurgerySimulation)
			return;

		float severeThreshold = MED82_Settings.m_fSevereInjuryDamageThreshold;
		float brokenThreshold = MED82_Settings.m_fBrokenBoneDamageThreshold;

		if (damageValue >= severeThreshold)
			SetHasSevereInjury(true);

		int limbFlag = HitZoneGroupToBrokenLimbFlag(hzGroup);
		if (limbFlag != 0 && damageValue >= brokenThreshold)
		{
			SetBrokenBoneOnLimb(hzGroup, true);
		}
		else if (dmgType == EDamageType.COLLISION && damageValue >= (brokenThreshold * 0.75))
		{
			if (!HasBrokenBoneOnLimb(ECharacterHitZoneGroup.LEFTLEG))
				SetBrokenBoneOnLimb(ECharacterHitZoneGroup.LEFTLEG, true);
			else
				SetBrokenBoneOnLimb(ECharacterHitZoneGroup.RIGHTLEG, true);
		}
	}

	bool TrySutureSevereInjury(out bool passedOutFromPain)
	{
		passedOutFromPain = false;

		if (!Replication.IsServer() || !m_bHasSevereInjury)
			return false;

		bool hasLidocaine = HasActiveLidocaine();

		m_bHasSevereInjury = false;
		Replication.BumpMe();

		if (!hasLidocaine && IsPatientConscious())
		{
			passedOutFromPain = true;
			TriggerPainPassOutServer(true);
		}

		return true;
	}

	bool TryResetBrokenBone(ECharacterHitZoneGroup group)
	{
		if (!Replication.IsServer() || m_iBrokenLimbsMask == 0)
			return false;

		int flag = HitZoneGroupToBrokenLimbFlag(group);
		if (flag != 0)
		{
			if ((m_iBrokenLimbsMask & flag) == 0)
				return false;

			m_iBrokenLimbsMask = m_iBrokenLimbsMask & ~flag;
			Replication.BumpMe();
			ApplyResetPainOutcomeServer();
			return true;
		}

		if ((m_iBrokenLimbsMask & MED82_EBrokenLimb.LEFT_ARM) != 0)
			m_iBrokenLimbsMask = m_iBrokenLimbsMask & ~MED82_EBrokenLimb.LEFT_ARM;
		else if ((m_iBrokenLimbsMask & MED82_EBrokenLimb.RIGHT_ARM) != 0)
			m_iBrokenLimbsMask = m_iBrokenLimbsMask & ~MED82_EBrokenLimb.RIGHT_ARM;
		else if ((m_iBrokenLimbsMask & MED82_EBrokenLimb.LEFT_LEG) != 0)
			m_iBrokenLimbsMask = m_iBrokenLimbsMask & ~MED82_EBrokenLimb.LEFT_LEG;
		else if ((m_iBrokenLimbsMask & MED82_EBrokenLimb.RIGHT_LEG) != 0)
			m_iBrokenLimbsMask = m_iBrokenLimbsMask & ~MED82_EBrokenLimb.RIGHT_LEG;
		else
			return false;

		Replication.BumpMe();
		ApplyResetPainOutcomeServer();
		return true;
	}

	protected void ApplyResetPainOutcomeServer()
	{
		if (HasActiveLidocaine() || !IsPatientConscious())
			return;

		TriggerPainPassOutServer(false);
	}

	protected bool IsPatientConscious()
	{
		IEntity owner = GetOwner();
		if (!owner)
			return false;

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(owner.FindComponent(SCR_CharacterControllerComponent));
		if (!controller)
			return false;

		return controller.GetLifeState() == ECharacterLifeState.ALIVE && !controller.IsUnconscious();
	}

	protected void TriggerPainPassOutServer(bool spikePain)
	{
		IEntity owner = GetOwner();
		if (!owner)
			return;

		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(owner);
		if (!character)
			return;

		SCR_CharacterDamageManagerComponent dmgMgr = SCR_CharacterDamageManagerComponent.Cast(character.GetDamageManager());
		if (!dmgMgr)
			return;

		if (spikePain)
		{
			ACE_Medical_PainHitZone painHZ = dmgMgr.ACE_Medical_GetPainHitZone();
			if (painHZ)
				painHZ.SetHealthScaled(0.0);
		}

		SCR_CharacterResilienceHitZone resilienceHZ = dmgMgr.GetResilienceHitZone();
		if (resilienceHZ)
			resilienceHZ.SetHealthScaled(0.0);

		dmgMgr.UpdateConsciousness();
	}

	void TickSurgery(float timeSlice)
	{
		if (!Replication.IsServer() || timeSlice <= 0.0)
			return;

		if (!m_bHasSevereInjury && m_iBrokenLimbsMask == 0)
			return;

		if (!MED82_Settings.m_bEnableSurgerySimulation)
			return;

		IEntity owner = GetOwner();
		if (!owner)
			return;

		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(owner);
		if (!character)
			return;

		CharacterControllerComponent controller = character.GetCharacterController();
		if (!controller || controller.GetLifeState() == ECharacterLifeState.DEAD)
			return;

		SCR_CharacterDamageManagerComponent dmgMgr = SCR_CharacterDamageManagerComponent.Cast(character.GetDamageManager());
		if (!dmgMgr)
			return;

		if (m_bHasSevereInjury)
		{
			float bleedPctPerMin = MED82_Settings.m_fSevereInjuryBleedPctPerMin;

			SCR_CharacterBloodHitZone bloodHZ = dmgMgr.GetBloodHitZone();
			if (bloodHZ && bleedPctPerMin > 0.0)
			{
				float maxBlood = bloodHZ.GetMaxHealth();
				float drainPerSec = maxBlood * (bleedPctPerMin * 0.01) / 60.0;
				float newBlood = Math.Max(0.0, bloodHZ.GetHealth() - (drainPerSec * timeSlice));
				bloodHZ.SetHealth(newBlood);
			}
		}

		if (m_iBrokenLimbsMask != 0)
		{
			float brokenBleedPctPerMin = MED82_Settings.m_fBrokenBoneBleedPctPerMin;
			SCR_CharacterBloodHitZone brokenBloodHZ = dmgMgr.GetBloodHitZone();
			if (brokenBloodHZ && brokenBleedPctPerMin > 0.0)
			{
				float maxBlood = brokenBloodHZ.GetMaxHealth();
				float drainPerSec = maxBlood * (brokenBleedPctPerMin * 0.01) / 60.0;
				float newBlood = Math.Max(0.0, brokenBloodHZ.GetHealth() - (drainPerSec * timeSlice));
				brokenBloodHZ.SetHealth(newBlood);
			}

			float painRatePctPerSec = MED82_Settings.m_fBrokenBonePainRatePctPerSec;
			float passOutThresholdPct = MED82_Settings.m_fPainPassOutThresholdPct;

			ACE_Medical_PainHitZone painHZ = dmgMgr.ACE_Medical_GetPainHitZone();
			if (painHZ)
			{
				float maxPainHealth = painHZ.GetMaxHealth();
				if (painRatePctPerSec > 0.0 && maxPainHealth > 0.0)
				{
					float painStep = maxPainHealth * (painRatePctPerSec * 0.01) * timeSlice;
					float regenComp = (maxPainHealth / ACE_PAIN_FULL_REGEN_TIME_S) * timeSlice;
					float newPainHealth = Math.Max(0.0, painHZ.GetHealth() - painStep - regenComp);
					painHZ.SetHealth(newPainHealth);
				}

				float effectiveHealthScaled = Math.Clamp(painHZ.GetHealthScaled() + dmgMgr.ACE_Medical_GetPainSuppression(), 0.0, 1.0);
				float effectivePainPct = (1.0 - effectiveHealthScaled) * 100.0;

				if (effectivePainPct >= passOutThresholdPct)
				{
					SCR_CharacterResilienceHitZone resilienceHZ = dmgMgr.GetResilienceHitZone();
					if (resilienceHZ && resilienceHZ.GetHealthScaled() > 0.0)
						resilienceHZ.SetHealthScaled(0.0);

					dmgMgr.UpdateConsciousness();
				}
			}
		}
	}

	override bool RplSave(ScriptBitWriter writer)
	{
		writer.WriteBool(m_bHasSevereInjury);
		writer.WriteInt(m_iBrokenLimbsMask);
		return true;
	}

	override bool RplLoad(ScriptBitReader reader)
	{
		reader.ReadBool(m_bHasSevereInjury);
		reader.ReadInt(m_iBrokenLimbsMask);
		return true;
	}

	void ResetSurgeryState()
	{
		if (!Replication.IsServer())
			return;

		m_bHasSevereInjury = false;
		m_iBrokenLimbsMask = 0;
		Replication.BumpMe();
	}
}
