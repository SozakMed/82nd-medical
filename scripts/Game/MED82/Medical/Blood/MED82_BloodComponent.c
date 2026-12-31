// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

sealed class MED82_BloodComponentClass : ScriptComponentClass
{
}

sealed class MED82_BloodComponent : ScriptComponent
{
	protected static const float REFERENCE_BLOOD_VOLUME_ML = 6000.0;
	protected static const float DEFAULT_BASE_FLOW_ML_PER_SEC = 12.5;

	protected static const float EFFECTIVENESS_WHOLE_BLOOD = 1.0;
	protected static const float EFFECTIVENESS_PLASMA = 0.85;
	protected static const float EFFECTIVENESS_SALINE = 0.65;

	[RplProp()]
	protected float m_fActiveInfusionVolumeML = 0.0;

	[RplProp()]
	protected float m_fTXAClottingFactor = 0.0;

	protected ref array<ref MED82_InfusionEntry> m_aActiveInfusions = {};
	protected IEntity m_pWrappedFluidBag;

	override protected void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		SetEventMask(owner, EntityEvent.INIT);
	}

	override protected void EOnInit(IEntity owner)
	{
		super.EOnInit(owner);

		if (!GetGame().InPlayMode() || !Replication.IsServer())
			return;

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(owner.FindComponent(SCR_CharacterControllerComponent));
		if (controller)
			controller.m_OnLifeStateChanged.Insert(OnLifeStateChanged);
	}

	override protected void OnDelete(IEntity owner)
	{
		if (owner)
		{
			SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(owner.FindComponent(SCR_CharacterControllerComponent));
			if (controller)
				controller.m_OnLifeStateChanged.Remove(OnLifeStateChanged);

			if (GetGame() && GetGame().InPlayMode() && Replication.IsServer())
			{
				MED82_InfusionSystem system = MED82_InfusionSystem.GetInstance(owner.GetWorld());
				if (system)
					system.Unregister(this);
			}
		}

		super.OnDelete(owner);
	}

	protected void OnLifeStateChanged(ECharacterLifeState previousLifeState, ECharacterLifeState newLifeState)
	{
		if (!Replication.IsServer())
			return;

		if (newLifeState == ECharacterLifeState.DEAD)
		{
			ClearAllInfusions();
			SetTXAClottingBoost(0.0);
		}
	}

	float GetActiveInfusionVolumeML()
	{
		return m_fActiveInfusionVolumeML;
	}

	bool HasActiveInfusions()
	{
		return m_fActiveInfusionVolumeML > 0.0 || !m_aActiveInfusions.IsEmpty();
	}

	float GetClottingFactor()
	{
		return m_fTXAClottingFactor;
	}

	float GetBleedingRateMultiplier()
	{
		return Math.Clamp(1.0 - m_fTXAClottingFactor, 0.2, 1.0);
	}

	void SetTXAClottingBoost(float clottingBoost)
	{
		if (!Replication.IsServer())
			return;

		float clamped = Math.Clamp(clottingBoost, 0.0, 0.8);
		if (Math.AbsFloat(m_fTXAClottingFactor - clamped) < 0.005)
			return;

		m_fTXAClottingFactor = clamped;
		Replication.BumpMe();
	}

	bool QueueInfusion(MED82_EFluidType fluidType, float volumeML)
	{
		if (!Replication.IsServer())
			return false;

		if (volumeML <= 0.0)
			return false;

		IEntity owner = GetOwner();
		if (!owner)
			return false;

		MED82_AccessComponent accessComp = MED82_AccessComponent.Cast(owner.FindComponent(MED82_AccessComponent));
		if (!accessComp || !accessComp.HasAnyVascularAccess())
			return false;

		MED82_InfusionEntry entry = new MED82_InfusionEntry(fluidType, volumeML);
		m_aActiveInfusions.Insert(entry);
		RecalculateActiveVolume();

		MED82_InfusionSystem system = MED82_InfusionSystem.GetInstance(owner.GetWorld());
		if (system)
			system.Register(this);

		return true;
	}

	float EstimateRemainingInfusionDurationS()
	{
		float totalML = m_fActiveInfusionVolumeML;
		if (totalML <= 0.0)
			return 15.0;

		float baseFlowMLPerSec = MED82_Settings.m_fBaseInfusionFlowMLPerSec;

		float flowMultiplier = 1.0;
		IEntity owner = GetOwner();
		if (owner)
		{
			MED82_AccessComponent accessComp = MED82_AccessComponent.Cast(owner.FindComponent(MED82_AccessComponent));
			if (accessComp)
				flowMultiplier = accessComp.GetTotalFlowRateMultiplier();
		}

		if (flowMultiplier <= 0.05)
			flowMultiplier = 0.5;

		return Math.Clamp(totalML / (baseFlowMLPerSec * flowMultiplier), 5.0, 600.0);
	}

	bool WrapFluidBagOnArm(notnull IEntity user, notnull IEntity item)
	{
		if (!Replication.IsServer())
			return false;

		IEntity owner = GetOwner();
		if (!owner)
			return false;

		SCR_SalineStorageComponent targetStorage = SCR_SalineStorageComponent.Cast(owner.FindComponent(SCR_SalineStorageComponent));
		if (targetStorage)
		{
			for (int i = 0, count = targetStorage.GetSlotsCount(); i < count; i++)
			{
				SCR_SalineBagStorageSlot slot = SCR_SalineBagStorageSlot.Cast(targetStorage.GetSlot(i));
				if (slot && slot.GetAssociatedHZGroup() == ECharacterHitZoneGroup.RIGHTARM && slot.GetAttachedEntity())
				{
					if (!item.IsDeleted())
						RplComponent.DeleteRplEntity(item, false);
					return true;
				}
			}
		}

		bool wrapped = false;
		SCR_SalineStorageComponent userStorage = SCR_SalineStorageComponent.Cast(user.FindComponent(SCR_SalineStorageComponent));
		if (userStorage)
		{
			float safetyDurationS = Math.Max(EstimateRemainingInfusionDurationS(), 15.0) + 5.0;
			wrapped = userStorage.AddSalineBagToSlot(owner, ECharacterHitZoneGroup.RIGHTARM, item, safetyDurationS);
		}

		if (wrapped)
		{
			m_pWrappedFluidBag = item;
		}
		else if (!item.IsDeleted())
		{
			RplComponent.DeleteRplEntity(item, false);
		}

		return wrapped;
	}

	void ClearArmWrapSlot()
	{
		if (!Replication.IsServer())
			return;

		IEntity trackedBag = m_pWrappedFluidBag;
		m_pWrappedFluidBag = null;

		if (!trackedBag || trackedBag.IsDeleted())
			return;

		IEntity owner = GetOwner();
		if (!owner)
			return;

		SCR_SalineStorageComponent targetStorage = SCR_SalineStorageComponent.Cast(owner.FindComponent(SCR_SalineStorageComponent));
		if (!targetStorage)
			return;

		for (int i = 0, count = targetStorage.GetSlotsCount(); i < count; i++)
		{
			SCR_SalineBagStorageSlot slot = SCR_SalineBagStorageSlot.Cast(targetStorage.GetSlot(i));
			if (!slot || slot.GetAssociatedHZGroup() != ECharacterHitZoneGroup.RIGHTARM)
				continue;

			if (slot.GetAttachedEntity() == trackedBag)
			{
				RplComponent.DeleteRplEntity(trackedBag, false);
				return;
			}
		}
	}

	void ClearAllInfusions()
	{
		if (!Replication.IsServer())
			return;

		m_aActiveInfusions.Clear();
		RecalculateActiveVolume();
		ClearArmWrapSlot();

		IEntity owner = GetOwner();
		if (owner)
		{
			MED82_InfusionSystem system = MED82_InfusionSystem.GetInstance(owner.GetWorld());
			if (system)
				system.Unregister(this);
		}
	}

	bool TickInfusions(float timeSlice)
	{
		if (!Replication.IsServer() || m_aActiveInfusions.IsEmpty())
			return false;

		IEntity owner = GetOwner();
		if (!owner)
			return false;

		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(owner);
		if (!character)
			return false;

		CharacterControllerComponent controller = character.GetCharacterController();
		if (!controller || controller.GetLifeState() == ECharacterLifeState.DEAD)
		{
			ClearAllInfusions();
			return false;
		}

		MED82_AccessComponent accessComp = MED82_AccessComponent.Cast(owner.FindComponent(MED82_AccessComponent));
		if (!accessComp || !accessComp.HasAnyVascularAccess())
		{
			ClearAllInfusions();
			return false;
		}

		float flowMultiplier = accessComp.GetTotalFlowRateMultiplier();

		if (flowMultiplier <= 0.0)
			return true;

		float baseFlowMLPerSec = MED82_Settings.m_fBaseInfusionFlowMLPerSec;

		float deliveredML = baseFlowMLPerSec * flowMultiplier * timeSlice;

		SCR_CharacterDamageManagerComponent dmgManager = SCR_CharacterDamageManagerComponent.Cast(character.GetDamageManager());
		SCR_CharacterBloodHitZone bloodHZ;
		if (dmgManager)
			bloodHZ = dmgManager.GetBloodHitZone();

		MED82_InfusionEntry current = m_aActiveInfusions[0];
		float infusedNowML = Math.Min(deliveredML, current.m_fVolumeRemainingML);
		current.m_fVolumeRemainingML -= infusedNowML;

		if (bloodHZ && infusedNowML > 0.0)
		{
			float effectiveness = GetFluidEffectiveness(current.m_eFluidType);
			float maxHealth = bloodHZ.GetMaxHealth();
			float restoredHealth = (infusedNowML / REFERENCE_BLOOD_VOLUME_ML) * maxHealth * effectiveness;
			float newHealth = Math.Min(maxHealth, bloodHZ.GetHealth() + restoredHealth);
			bloodHZ.SetHealth(newHealth);
		}

		if (current.m_fVolumeRemainingML <= 0.01)
			m_aActiveInfusions.RemoveOrdered(0);

		RecalculateActiveVolume();

		if (m_aActiveInfusions.IsEmpty())
		{
			ClearArmWrapSlot();
			return false;
		}

		return true;
	}

	protected void RecalculateActiveVolume()
	{
		float total = 0.0;
		foreach (MED82_InfusionEntry entry : m_aActiveInfusions)
		{
			total += entry.m_fVolumeRemainingML;
		}

		if (Math.AbsFloat(m_fActiveInfusionVolumeML - total) >= 1.0 || (total == 0.0 && m_fActiveInfusionVolumeML != 0.0))
		{
			m_fActiveInfusionVolumeML = total;
			Replication.BumpMe();
		}
	}

	protected static float GetFluidEffectiveness(MED82_EFluidType fluidType)
	{
		switch (fluidType)
		{
			case MED82_EFluidType.WHOLE_BLOOD: return EFFECTIVENESS_WHOLE_BLOOD;
			case MED82_EFluidType.PLASMA:      return EFFECTIVENESS_PLASMA;
			case MED82_EFluidType.SALINE:      return EFFECTIVENESS_SALINE;
		}

		return EFFECTIVENESS_SALINE;
	}

	override bool RplSave(ScriptBitWriter writer)
	{
		writer.WriteFloat(m_fActiveInfusionVolumeML);
		writer.WriteFloat(m_fTXAClottingFactor);
		return true;
	}

	override bool RplLoad(ScriptBitReader reader)
	{
		reader.ReadFloat(m_fActiveInfusionVolumeML);
		reader.ReadFloat(m_fTXAClottingFactor);
		return true;
	}
}
