// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU GPL v2 or later; see LICENSE.
// ABSOLUTELY NO WARRANTY; see LICENSE for details.

enum MED82_EMenuActionType
{
	ESTABLISH_IV_16G = 0,
	ESTABLISH_IV_20G = 1,
	ESTABLISH_IO = 2,
	CHECK_VITALS = 4,
	AED_ATTACH_PADS = 5,
	AED_DETACH_PADS = 6,
	AED_ANALYZE = 7,
	AED_SHOCK = 8,
	ADMIN_BLOOD_BAG = 9,
	ADMIN_PLASMA_BAG = 10,
	ADMIN_SALINE_BAG = 11,
	ADMIN_FENTANYL = 12,
	ADMIN_TXA = 13,
	ADMIN_AMIODARONE = 14,
	ADMIN_LIDOCAINE = 15,
	ADMIN_ONDANSETRON = 16,
	ADMIN_NOREPINEPHRINE = 17,
	ADMIN_MORPHINE = 19,
	ADMIN_EPINEPHRINE = 20,
	ADMIN_PHENYLEPHRINE = 21,
	ADMIN_METOPROLOL = 22,
	ADMIN_ATROPINE = 23,
	ADMIN_NALOXONE = 24,
	ADMIN_AMMONIUM_CARBONATE = 25,
	BANDAGE = 26,
	TOURNIQUET_APPLY = 27,
	TOURNIQUET_REMOVE = 28,
	CPR = 29,
	SUTURE_SEVERE = 32,
	RESET_BROKEN_BONE = 33,
	CHEST_SEAL = 34,
	NCD = 35,
	AED_CHARGE = 36
}

enum MED82_ETourniquetBit
{
	LEFT_ARM = 1 << 0,
	RIGHT_ARM = 1 << 1,
	LEFT_LEG = 1 << 2,
	RIGHT_LEG = 1 << 3
}

enum MED82_EBleedingBit
{
	HEAD = 1 << 0,
	CHEST = 1 << 1,
	LEFT_ARM = 1 << 2,
	RIGHT_ARM = 1 << 3,
	LEFT_LEG = 1 << 4,
	RIGHT_LEG = 1 << 5
}

sealed class MED82_MonitorSnapshot : Managed
{
	RplId m_PatientId = RplId.Invalid();

	float m_fHeartRate = 0.0;
	float m_fSystolicBP = 0.0;
	float m_fDiastolicBP = 0.0;
	float m_fSpO2 = 0.0;
	float m_fRespiratoryRate = 0.0;
	float m_fEtCO2 = 0.0;

	float m_fFlowRateMultiplier = 0.0;
	float m_fFlowRateMLPerMin = 0.0;
	float m_fActiveInfusionML = 0.0;

	int m_eVitalState = ACE_Medical_EVitalStateID.STABLE;
	int m_iCardiacRhythm = MED82_ECardiacRhythm.SINUS;

	int m_iAccessMask = 0;
	int m_iTourniquetMask = 0;
	int m_iBleedingMask = 0;
	int m_iDamagedMask = 0;
	int m_iStatusFlags = 0;

	int m_iBloodVolumePct = -1;
	int m_iPainPct = -1;

	bool m_bOutOfRange = false;

	string m_sTreatmentLog = "";

	static const int FLAG_TENSION_PNEUMO = 1 << 2;
	static const int FLAG_CPR_ACTIVE = 1 << 3;
	static const int FLAG_AED_PADS_ATTACHED = 1 << 4;
	static const int FLAG_IV_PAUSED_ARREST = 1 << 5;
	static const int FLAG_AED_CHARGING = 1 << 6;
	static const int FLAG_AED_CHARGED = 1 << 7;
	static const int FLAG_AED_DEPLOYING = 1 << 0;
	static const int FLAG_AED_IN_USE_ELSEWHERE = 1 << 1;

	bool HasTensionPneumothorax()
	{
		return (m_iStatusFlags & FLAG_TENSION_PNEUMO) != 0;
	}

	bool IsCPRPerformed()
	{
		return (m_iStatusFlags & FLAG_CPR_ACTIVE) != 0;
	}

	bool AreAEDPadsAttached()
	{
		return (m_iStatusFlags & FLAG_AED_PADS_ATTACHED) != 0;
	}

	bool IsAEDCharging()
	{
		return (m_iStatusFlags & FLAG_AED_CHARGING) != 0;
	}

	bool IsAEDCharged()
	{
		return (m_iStatusFlags & FLAG_AED_CHARGED) != 0;
	}

	bool IsAEDDeploying()
	{
		return (m_iStatusFlags & FLAG_AED_DEPLOYING) != 0;
	}

	bool IsAEDInUseElsewhere()
	{
		return (m_iStatusFlags & FLAG_AED_IN_USE_ELSEWHERE) != 0;
	}

	bool IsIVPausedInArrest()
	{
		return (m_iStatusFlags & FLAG_IV_PAUSED_ARREST) != 0;
	}

	bool HasAnyAccess()
	{
		if (GetAccessAtSite(MED82_EAccessSite.STERNUM) != MED82_EAccessType.NONE)
			return true;

		if (GetAccessAtSite(MED82_EAccessSite.LEFT_ARM) != MED82_EAccessType.NONE && !IsTourniquetted(MED82_ETourniquetBit.LEFT_ARM))
			return true;

		if (GetAccessAtSite(MED82_EAccessSite.RIGHT_ARM) != MED82_EAccessType.NONE && !IsTourniquetted(MED82_ETourniquetBit.RIGHT_ARM))
			return true;

		if (GetAccessAtSite(MED82_EAccessSite.LEFT_LEG) != MED82_EAccessType.NONE && !IsTourniquetted(MED82_ETourniquetBit.LEFT_LEG))
			return true;

		if (GetAccessAtSite(MED82_EAccessSite.RIGHT_LEG) != MED82_EAccessType.NONE && !IsTourniquetted(MED82_ETourniquetBit.RIGHT_LEG))
			return true;

		return false;
	}

	MED82_EAccessType GetAccessAtSite(MED82_EAccessSite site)
	{
		if (site < 0 || site >= MED82_EAccessSite.COUNT)
			return MED82_EAccessType.NONE;

		int shift = site * 2;
		return (m_iAccessMask >> shift) & 3;
	}

	bool IsTourniquetted(MED82_ETourniquetBit bit)
	{
		return (m_iTourniquetMask & bit) != 0;
	}

	bool IsRegionBleeding(MED82_EBleedingBit bit)
	{
		return (m_iBleedingMask & bit) != 0;
	}

	bool IsRegionDamaged(MED82_EBleedingBit bit)
	{
		return (m_iDamagedMask & bit) != 0;
	}

	static MED82_EBleedingBit GroupToRegionBit(ECharacterHitZoneGroup group)
	{
		switch (group)
		{
			case ECharacterHitZoneGroup.HEAD:
				return MED82_EBleedingBit.HEAD;
			case ECharacterHitZoneGroup.UPPERTORSO:
			case ECharacterHitZoneGroup.LOWERTORSO:
				return MED82_EBleedingBit.CHEST;
			case ECharacterHitZoneGroup.LEFTARM:
				return MED82_EBleedingBit.LEFT_ARM;
			case ECharacterHitZoneGroup.RIGHTARM:
				return MED82_EBleedingBit.RIGHT_ARM;
			case ECharacterHitZoneGroup.LEFTLEG:
				return MED82_EBleedingBit.LEFT_LEG;
			case ECharacterHitZoneGroup.RIGHTLEG:
				return MED82_EBleedingBit.RIGHT_LEG;
		}

		return 0;
	}

	static MED82_EBleedingBit HitZoneToRegionBit(notnull HitZone hitZone)
	{
		SCR_CharacterHitZone charHZ = SCR_CharacterHitZone.Cast(hitZone);
		if (!charHZ)
			return 0;

		string hzName = hitZone.GetName();
		if (hzName == "Neck")
			return MED82_EBleedingBit.HEAD;
		if (hzName == "Abdomen" || hzName == "Hips")
			return MED82_EBleedingBit.CHEST;

		MED82_EBleedingBit groupBit = GroupToRegionBit(charHZ.GetHitZoneGroup());
		if (groupBit != 0)
			return groupBit;

		if (hzName == "Head")
			return MED82_EBleedingBit.HEAD;
		if (hzName == "Chest")
			return MED82_EBleedingBit.CHEST;
		if (hzName == "LArm" || hzName == "LForearm" || hzName == "LHand")
			return MED82_EBleedingBit.LEFT_ARM;
		if (hzName == "RArm" || hzName == "RForearm" || hzName == "RHand")
			return MED82_EBleedingBit.RIGHT_ARM;
		if (hzName == "LThigh" || hzName == "LCalf" || hzName == "LFoot")
			return MED82_EBleedingBit.LEFT_LEG;
		if (hzName == "RThigh" || hzName == "RCalf" || hzName == "RFoot")
			return MED82_EBleedingBit.RIGHT_LEG;

		return 0;
	}

	static string GetVitalStateLabel(int vitalState)
	{
		switch (vitalState)
		{
			case ACE_Medical_EVitalStateID.STABLE:
				return "STABLE";
			case ACE_Medical_EVitalStateID.UNSTABLE:
				return "UNSTABLE";
			case ACE_Medical_EVitalStateID.CRITICAL:
				return "CRITICAL";
			case ACE_Medical_EVitalStateID.RESUSCITATION:
				return "RESUSCITATION";
			case ACE_Medical_EVitalStateID.CARDIAC_ARREST:
				return "CARDIAC ARREST";
		}

		return "UNKNOWN";
	}

	static string GetRhythmLabel(int rhythm)
	{
		switch (rhythm)
		{
			case MED82_ECardiacRhythm.SINUS:
				return "NORMAL SINUS RHYTHM";
			case MED82_ECardiacRhythm.SINUS_BRADYCARDIA:
				return "SINUS BRADYCARDIA";
			case MED82_ECardiacRhythm.SINUS_TACHYCARDIA:
				return "SINUS TACHYCARDIA";
			case MED82_ECardiacRhythm.VT:
				return "V-TACH - SHOCK ADVISED";
			case MED82_ECardiacRhythm.VF:
				return "V-FIB - SHOCK ADVISED";
			case MED82_ECardiacRhythm.PEA:
				return "ASYSTOLE - CPR REQUIRED";
			case MED82_ECardiacRhythm.ASYSTOLE:
				return "ASYSTOLE - CPR REQUIRED";
		}

		return "NO SIGNAL";
	}

	static bool IsShockableRhythm(int rhythm)
	{
		return rhythm == MED82_ECardiacRhythm.VT || rhythm == MED82_ECardiacRhythm.VF;
	}
}
