// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

sealed class MED82_AccessComponentClass : ScriptComponentClass
{
}

sealed class MED82_AccessComponent : ScriptComponent
{
	protected static const int BITS_PER_SITE = 2;
	protected static const int SITE_MASK = 3;

	protected static const ResourceName STERNAL_IO_VISUAL_PREFAB = "{6EF5C10000000411}Prefabs/Props/Medical/MED82_SternalIOPort_Visual.et";
	protected static const string STERNAL_IO_BONE_NAME = "Spine4";

	[RplProp(onRplName: "OnAccessMaskChanged")]
	protected int m_iAccessMask = 0;

	protected IEntity m_pSternalIOVisual;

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

		SyncSternalIOVisual();

		if (!Replication.IsServer())
			return;

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(owner.FindComponent(SCR_CharacterControllerComponent));
		if (controller)
			controller.m_OnLifeStateChanged.Insert(OnLifeStateChanged);
	}

	override protected void OnDelete(IEntity owner)
	{
		DestroySternalIOVisual();

		if (owner)
		{
			SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(owner.FindComponent(SCR_CharacterControllerComponent));
			if (controller)
				controller.m_OnLifeStateChanged.Remove(OnLifeStateChanged);
		}

		super.OnDelete(owner);
	}

	protected void OnLifeStateChanged(ECharacterLifeState previousLifeState, ECharacterLifeState newLifeState)
	{
		if (!Replication.IsServer())
			return;

		if (newLifeState == ECharacterLifeState.DEAD)
			ClearAllAccess();
	}

	MED82_EAccessType GetAccessAtSite(MED82_EAccessSite site)
	{
		if (site < 0 || site >= MED82_EAccessSite.COUNT)
			return MED82_EAccessType.NONE;

		int shift = site * BITS_PER_SITE;
		return (m_iAccessMask >> shift) & SITE_MASK;
	}

	bool HasIVAccess()
	{
		return GetIVLineCount() > 0;
	}

	bool HasIOAccess()
	{
		return GetIOLineCount() > 0;
	}

	bool HasAnyVascularAccess()
	{
		for (int i = 0; i < MED82_EAccessSite.COUNT; i++)
		{
			if (GetAccessAtSite(i) != MED82_EAccessType.NONE && !IsSiteTourniquetted(i))
				return true;
		}

		return false;
	}

	int GetIVLineCount()
	{
		int count = 0;
		for (int i = 0; i < MED82_EAccessSite.COUNT; i++)
		{
			MED82_EAccessType t = GetAccessAtSite(i);
			if (t == MED82_EAccessType.IV_16G || t == MED82_EAccessType.IV_20G)
				count++;
		}
		return count;
	}

	int GetIV20GLineCount()
	{
		int count = 0;
		for (int i = 0; i < MED82_EAccessSite.COUNT; i++)
		{
			if (GetAccessAtSite(i) == MED82_EAccessType.IV_20G)
				count++;
		}
		return count;
	}

	int GetIV16GLineCount()
	{
		int count = 0;
		for (int i = 0; i < MED82_EAccessSite.COUNT; i++)
		{
			if (GetAccessAtSite(i) == MED82_EAccessType.IV_16G)
				count++;
		}
		return count;
	}

	int GetIOLineCount()
	{
		int count = 0;
		for (int i = 0; i < MED82_EAccessSite.COUNT; i++)
		{
			if (GetAccessAtSite(i) == MED82_EAccessType.IO_FAST1)
				count++;
		}
		return count;
	}

	float GetTotalFlowRateMultiplier()
	{
		float iv20Rate = MED82_Settings.m_fIV20GFlowRateMultiplier;
		float iv16Rate = MED82_Settings.m_fIV16GFlowRateMultiplier;
		float ioRate = MED82_Settings.m_fIOFAST1FlowRateMultiplier;
		float refHR = MED82_Settings.m_fFlowRateReferenceHR;

		float ivHrScale = 1.0;
		IEntity owner = GetOwner();
		if (owner)
		{
			ACE_Medical_VitalsComponent vitals = ACE_Medical_VitalsComponent.Cast(owner.FindComponent(ACE_Medical_VitalsComponent));
			if (vitals)
			{
				ACE_Medical_EVitalStateID stateId = vitals.GetVitalStateID();
				if (stateId == ACE_Medical_EVitalStateID.CARDIAC_ARREST || stateId == ACE_Medical_EVitalStateID.RESUSCITATION)
				{
					ivHrScale = 0.0;
				}
				else
				{
					float currentHR = vitals.GetHeartRate();
					ivHrScale = Math.Clamp(currentHR / refHR, 0.0, 1.0);
				}
			}
		}

		float total = 0.0;
		for (int i = 0; i < MED82_EAccessSite.COUNT; i++)
		{
			if (IsSiteTourniquetted(i))
				continue;

			MED82_EAccessType accessType = GetAccessAtSite(i);
			if (accessType == MED82_EAccessType.IV_20G)
				total += iv20Rate * ivHrScale;
			else if (accessType == MED82_EAccessType.IV_16G)
				total += iv16Rate * ivHrScale;
			else if (accessType == MED82_EAccessType.IO_FAST1)
				total += ioRate;
		}

		return total;
	}

	bool CanEstablishAccess(MED82_EAccessSite site, MED82_EAccessType type, out SCR_EConsumableFailReason failReason = SCR_EConsumableFailReason.NONE)
	{
		if (site < 0 || site >= MED82_EAccessSite.COUNT || type == MED82_EAccessType.NONE)
			return false;

		MED82_EAccessType current = GetAccessAtSite(site);

		if (type == MED82_EAccessType.IV_16G || type == MED82_EAccessType.IV_20G)
		{
			if (!IsLimbSite(site))
				return false;

			if (type == MED82_EAccessType.IV_16G)
			{
				if (current == MED82_EAccessType.IV_16G)
				{
					failReason = SCR_EConsumableFailReason.ALREADY_APPLIED;
					return false;
				}

				if (current != MED82_EAccessType.NONE && current != MED82_EAccessType.IV_20G)
				{
					failReason = SCR_EConsumableFailReason.ALREADY_APPLIED;
					return false;
				}
			}
			else if (current != MED82_EAccessType.NONE)
			{
				failReason = SCR_EConsumableFailReason.ALREADY_APPLIED;
				return false;
			}

			if (IsSiteTourniquetted(site))
			{
				failReason = SCR_EConsumableFailReason.UNDAMAGED;
				return false;
			}

			return true;
		}

		if (type == MED82_EAccessType.IO_FAST1)
		{
			if (current != MED82_EAccessType.NONE)
			{
				failReason = SCR_EConsumableFailReason.ALREADY_APPLIED;
				return false;
			}

			return site == MED82_EAccessSite.STERNUM;
		}

		return false;
	}

	bool TryEstablishAccess(MED82_EAccessSite site, MED82_EAccessType type)
	{
		if (!Replication.IsServer())
			return false;

		SCR_EConsumableFailReason failReason;
		if (!CanEstablishAccess(site, type, failReason))
			return false;

		SetAccessAtSiteInternal(site, type);
		return true;
	}

	void ClearAllAccess()
	{
		if (!Replication.IsServer())
			return;

		if (m_iAccessMask == 0)
			return;

		m_iAccessMask = 0;
		Replication.BumpMe();
		SyncSternalIOVisual();
	}

	MED82_EAccessSite FindFirstAvailableIVSite(MED82_EAccessType type = MED82_EAccessType.IV_20G)
	{
		SCR_EConsumableFailReason unusedReason;
		for (int i = MED82_EAccessSite.LEFT_ARM; i <= MED82_EAccessSite.RIGHT_LEG; i++)
		{
			if (GetAccessAtSite(i) == MED82_EAccessType.NONE && CanEstablishAccess(i, type, unusedReason))
				return i;
		}

		if (type == MED82_EAccessType.IV_16G)
		{
			for (int j = MED82_EAccessSite.LEFT_ARM; j <= MED82_EAccessSite.RIGHT_LEG; j++)
			{
				if (GetAccessAtSite(j) == MED82_EAccessType.IV_20G && CanEstablishAccess(j, type, unusedReason))
					return j;
			}
		}

		return MED82_EAccessSite.COUNT;
	}

	bool IsSiteTourniquetted(MED82_EAccessSite site)
	{
		if (!IsLimbSite(site))
			return false;

		ChimeraCharacter ownerChar = ChimeraCharacter.Cast(GetOwner());
		if (!ownerChar)
			return false;

		SCR_CharacterDamageManagerComponent damageManager = SCR_CharacterDamageManagerComponent.Cast(ownerChar.GetDamageManager());
		if (!damageManager)
			return false;

		ECharacterHitZoneGroup hzGroup = AccessSiteToHitZoneGroup(site);
		return damageManager.GetGroupTourniquetted(hzGroup);
	}

	int GetAccessBitmask()
	{
		return m_iAccessMask;
	}

	protected void SetAccessAtSiteInternal(MED82_EAccessSite site, MED82_EAccessType type)
	{
		int shift = site * BITS_PER_SITE;
		int cleared = m_iAccessMask & ~(SITE_MASK << shift);
		int updated = cleared | ((type & SITE_MASK) << shift);

		if (updated == m_iAccessMask)
			return;

		m_iAccessMask = updated;
		Replication.BumpMe();
		SyncSternalIOVisual();
	}

	protected void OnAccessMaskChanged()
	{
		SyncSternalIOVisual();
	}

	protected void SyncSternalIOVisual()
	{
		if (System.IsConsoleApp() || !GetGame() || !GetGame().InPlayMode())
			return;

		bool hasSternalIO = (GetAccessAtSite(MED82_EAccessSite.STERNUM) == MED82_EAccessType.IO_FAST1);
		if (!hasSternalIO)
		{
			DestroySternalIOVisual();
			return;
		}

		if (m_pSternalIOVisual && !m_pSternalIOVisual.IsDeleted())
			return;

		IEntity owner = GetOwner();
		if (!owner)
			return;

		Animation anim = owner.GetAnimation();
		if (!anim)
			return;

		TNodeId pivotIndex = anim.GetBoneIndex(STERNAL_IO_BONE_NAME);
		if (pivotIndex < 0)
			return;

		Resource res = Resource.Load(STERNAL_IO_VISUAL_PREFAB);
		if (!res || !res.IsValid())
			return;

		m_pSternalIOVisual = GetGame().SpawnEntityPrefabLocal(res);
		if (!m_pSternalIOVisual)
			return;

		owner.AddChild(m_pSternalIOVisual, pivotIndex, EAddChildFlags.NONE);
		vector localMat[4];
		Math3D.MatrixIdentity4(localMat);
		m_pSternalIOVisual.SetLocalTransform(localMat);
	}

	protected void DestroySternalIOVisual()
	{
		if (!m_pSternalIOVisual)
			return;

		IEntity owner = GetOwner();
		if (owner && !m_pSternalIOVisual.IsDeleted())
			owner.RemoveChild(m_pSternalIOVisual, true);

		if (!m_pSternalIOVisual.IsDeleted())
			SCR_EntityHelper.DeleteEntityAndChildren(m_pSternalIOVisual);

		m_pSternalIOVisual = null;
	}

	override bool RplSave(ScriptBitWriter writer)
	{
		writer.WriteInt(m_iAccessMask);
		return true;
	}

	override bool RplLoad(ScriptBitReader reader)
	{
		reader.ReadInt(m_iAccessMask);
		SyncSternalIOVisual();
		return true;
	}

	static bool IsLimbSite(MED82_EAccessSite site)
	{
		return site == MED82_EAccessSite.LEFT_ARM
			|| site == MED82_EAccessSite.RIGHT_ARM
			|| site == MED82_EAccessSite.LEFT_LEG
			|| site == MED82_EAccessSite.RIGHT_LEG;
	}

	static MED82_EAccessSite HitZoneGroupToAccessSite(ECharacterHitZoneGroup group)
	{
		switch (group)
		{
			case ECharacterHitZoneGroup.LEFTARM:
				return MED82_EAccessSite.LEFT_ARM;
			case ECharacterHitZoneGroup.RIGHTARM:
				return MED82_EAccessSite.RIGHT_ARM;
			case ECharacterHitZoneGroup.LEFTLEG:
				return MED82_EAccessSite.LEFT_LEG;
			case ECharacterHitZoneGroup.RIGHTLEG:
				return MED82_EAccessSite.RIGHT_LEG;
			case ECharacterHitZoneGroup.UPPERTORSO:
				return MED82_EAccessSite.STERNUM;
		}

		return MED82_EAccessSite.COUNT;
	}

	static ECharacterHitZoneGroup AccessSiteToHitZoneGroup(MED82_EAccessSite site)
	{
		switch (site)
		{
			case MED82_EAccessSite.LEFT_ARM:
				return ECharacterHitZoneGroup.LEFTARM;
			case MED82_EAccessSite.RIGHT_ARM:
				return ECharacterHitZoneGroup.RIGHTARM;
			case MED82_EAccessSite.LEFT_LEG:
				return ECharacterHitZoneGroup.LEFTLEG;
			case MED82_EAccessSite.RIGHT_LEG:
				return ECharacterHitZoneGroup.RIGHTLEG;
			case MED82_EAccessSite.STERNUM:
				return ECharacterHitZoneGroup.UPPERTORSO;
		}

		return ECharacterHitZoneGroup.VIRTUAL;
	}
}
