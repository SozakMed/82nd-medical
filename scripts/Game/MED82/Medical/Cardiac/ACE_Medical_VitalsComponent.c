// 82nd Medical (MED82_Medical) - derived from / extending ACE Anvil
// Copyright (C) 2024 acemod
// Copyright (C) 2026 82nd Medical mod authors
// Modified by the 82nd Medical mod authors, 2026: Modifies ACE_Medical_VitalsComponent to integrate MED82 cardiac arrest state, CPR tracking, and drug bradycardia.
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

modded class ACE_Medical_VitalsComponent : ScriptComponent
{
	protected float m_fMED82DrugBradycardiaDropBPM = 0.0;
	protected float m_fMED82PhenylephrineBradyBPM = 0.0;
	protected float m_fMED82PhenylephrineExpireTimeMs = 0.0;
	protected float m_fMED82NorepiExpireTimeMs = 0.0;
	protected float m_fMED82OndansetronExpireTimeMs = 0.0;

	override void SetVitalStateID(ACE_Medical_EVitalStateID newStateID)
	{
		ACE_Medical_EVitalStateID previousState = m_eVitalStateID;
		super.SetVitalStateID(newStateID);

		if (previousState == newStateID || !Replication.IsServer())
			return;

		IEntity owner = GetOwner();
		if (!owner)
			return;

		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(owner.FindComponent(MED82_CardiacComponent));
		if (cardiacComp)
			cardiacComp.OnVitalStateChanged(previousState, newStateID);
	}

	override void SetIsCPRPerformed(bool isPerformed)
	{
		bool wasPerformed = m_bIsCPRPerformed;
		super.SetIsCPRPerformed(isPerformed);

		if (!wasPerformed && isPerformed && Replication.IsServer())
		{
			IEntity owner = GetOwner();
			if (owner)
			{
				MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(owner.FindComponent(MED82_CardiacComponent));
				if (cardiacComp)
					cardiacComp.OnCPRStarted();
			}
		}
	}

	override float GetHeartRateMedicationAdjustment()
	{
		float adj = super.GetHeartRateMedicationAdjustment();
		adj -= m_fMED82DrugBradycardiaDropBPM;

		if (MED82_IsPhenylephrineActive())
			adj -= m_fMED82PhenylephrineBradyBPM;

		return adj;
	}

	override void Reset()
	{
		super.Reset();
		MED82_ClearPharmaStates();
	}

	protected float MED82_GetWorldTimeMs()
	{
		IEntity owner = GetOwner();
		if (owner && owner.GetWorld())
			return owner.GetWorld().GetWorldTime();

		return 0.0;
	}

	void MED82_InduceDrugBradycardia(float dropBPM)
	{
		if (!Replication.IsServer())
			return;

		m_fMED82DrugBradycardiaDropBPM = Math.Clamp(m_fMED82DrugBradycardiaDropBPM + dropBPM, 0.0, 45.0);
	}

	bool MED82_HasBradycardia()
	{
		if (m_fMED82DrugBradycardiaDropBPM > 0.0)
			return true;

		if (MED82_IsPhenylephrineActive() && m_fMED82PhenylephrineBradyBPM > 0.0)
			return true;

		return m_fHeartRateBPM > 0.0 && m_fHeartRateBPM < 55.0;
	}

	bool MED82_ClearBradycardia()
	{
		if (!Replication.IsServer())
			return false;

		bool hadBrady = (m_fMED82DrugBradycardiaDropBPM > 0.0) || (m_fMED82PhenylephrineBradyBPM > 0.0) || (m_fHeartRateBPM > 0.0 && m_fHeartRateBPM < 55.0);
		float restoreBPM = m_fMED82DrugBradycardiaDropBPM + m_fMED82PhenylephrineBradyBPM;
		m_fMED82DrugBradycardiaDropBPM = 0.0;
		m_fMED82PhenylephrineBradyBPM = 0.0;

		if (m_eVitalStateID != ACE_Medical_EVitalStateID.CARDIAC_ARREST && m_eVitalStateID != ACE_Medical_EVitalStateID.RESUSCITATION)
		{
			if (restoreBPM > 0.0)
				SetHeartRate(Math.Max(m_fHeartRateBPM + restoreBPM, 65.0));
			else if (m_fHeartRateBPM > 0.0 && m_fHeartRateBPM < 60.0)
				SetHeartRate(70.0);
		}

		IEntity owner = GetOwner();
		if (owner)
		{
			MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(owner.FindComponent(MED82_CardiacComponent));
			if (cardiacComp)
				cardiacComp.UpdateRhythmFromVitals();
		}

		return hadBrady;
	}

	void MED82_OnNorepinephrineAdministered(float durationSeconds = 120.0)
	{
		if (!Replication.IsServer())
			return;

		m_fMED82NorepiExpireTimeMs = MED82_GetWorldTimeMs() + (durationSeconds * 1000.0);
	}

	void MED82_OnPhenylephrineAdministered(float durationSeconds = 120.0)
	{
		if (!Replication.IsServer())
			return;

		m_fMED82PhenylephrineExpireTimeMs = MED82_GetWorldTimeMs() + (durationSeconds * 1000.0);
		m_fMED82PhenylephrineBradyBPM = Math.RandomFloatInclusive(5.0, 15.0);
	}

	void MED82_OnOndansetronAdministered(float durationSeconds = 600.0)
	{
		if (!Replication.IsServer())
			return;

		m_fMED82OndansetronExpireTimeMs = MED82_GetWorldTimeMs() + (durationSeconds * 1000.0);
	}

	bool MED82_IsNorepinephrineActive()
	{
		return m_fMED82NorepiExpireTimeMs > 0.0 && MED82_GetWorldTimeMs() < m_fMED82NorepiExpireTimeMs;
	}

	bool MED82_IsPhenylephrineActive()
	{
		return m_fMED82PhenylephrineExpireTimeMs > 0.0 && MED82_GetWorldTimeMs() < m_fMED82PhenylephrineExpireTimeMs;
	}

	bool MED82_IsOndansetronActive()
	{
		return m_fMED82OndansetronExpireTimeMs > 0.0 && MED82_GetWorldTimeMs() < m_fMED82OndansetronExpireTimeMs;
	}

	float MED82_GetVasoactiveMAPMultiplier()
	{
		float mult = 1.0;

		if (MED82_IsNorepinephrineActive())
			mult += 0.15;

		if (MED82_IsPhenylephrineActive())
			mult += 0.30;

		return Math.Max(0.4, mult);
	}

	void MED82_ClearPharmaStates()
	{
		m_fMED82DrugBradycardiaDropBPM = 0.0;
		m_fMED82PhenylephrineBradyBPM = 0.0;
		m_fMED82PhenylephrineExpireTimeMs = 0.0;
		m_fMED82NorepiExpireTimeMs = 0.0;
		m_fMED82OndansetronExpireTimeMs = 0.0;
	}
}
