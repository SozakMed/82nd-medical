// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU GPL v2 or later; see LICENSE.
// ABSOLUTELY NO WARRANTY; see LICENSE for details.

sealed class MED82_AEDComponentClass : ScriptComponentClass
{
}

sealed class MED82_AEDComponent : ScriptComponent
{
	[RplProp()]
	protected RplId m_BoundPatientId = RplId.Invalid();

	RplId GetBoundPatientId()
	{
		return m_BoundPatientId;
	}

	void BindToPatient(RplId patientId)
	{
		if (!Replication.IsServer())
			return;

		if (m_BoundPatientId == patientId)
			return;

		m_BoundPatientId = patientId;
		Replication.BumpMe();
	}

	void ClearBoundPatient()
	{
		if (!Replication.IsServer())
			return;

		if (!m_BoundPatientId.IsValid())
			return;

		m_BoundPatientId = RplId.Invalid();
		Replication.BumpMe();
	}

	bool IsBoundToActivePatient()
	{
		if (!m_BoundPatientId.IsValid())
			return false;

		SCR_ChimeraCharacter patient = SCR_ChimeraCharacter.Cast(Replication.FindItem(m_BoundPatientId));
		if (!patient || patient.IsDeleted())
		{
			if (Replication.IsServer())
				ClearBoundPatient();
			return false;
		}

		SCR_CharacterControllerComponent patientCtrl = SCR_CharacterControllerComponent.Cast(patient.GetCharacterController());
		if (patientCtrl && patientCtrl.GetLifeState() == ECharacterLifeState.DEAD)
		{
			if (Replication.IsServer())
				ClearBoundPatient();
			return false;
		}

		MED82_CardiacComponent cardiac = MED82_CardiacComponent.Cast(patient.FindComponent(MED82_CardiacComponent));
		if (!cardiac || (!cardiac.AreAEDPadsAttached() && !cardiac.IsAEDDeployedOnly()))
		{
			if (Replication.IsServer())
				ClearBoundPatient();
			return false;
		}

		return true;
	}

	bool IsAvailableForPatient(RplId patientId)
	{
		if (!IsBoundToActivePatient())
			return true;

		return patientId.IsValid() && m_BoundPatientId == patientId;
	}

	static bool HasAEDInInventory(IEntity user)
	{
		if (!user)
			return false;

		SCR_InventoryStorageManagerComponent invMgr = SCR_InventoryStorageManagerComponent.Cast(user.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!invMgr)
			return false;

		return invMgr.FindItem(new MED82_AEDItemPredicate()) != null;
	}

	static MED82_AEDComponent FindAvailableAEDInInventory(IEntity user, RplId patientId)
	{
		if (!user)
			return null;

		SCR_InventoryStorageManagerComponent invMgr = SCR_InventoryStorageManagerComponent.Cast(user.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!invMgr)
			return null;

		array<IEntity> matches = {};
		invMgr.FindItems(matches, new MED82_AEDItemPredicate());

		MED82_AEDComponent firstFree = null;
		foreach (IEntity item : matches)
		{
			if (!item || item.IsDeleted())
				continue;

			MED82_AEDComponent aed = MED82_AEDComponent.Cast(item.FindComponent(MED82_AEDComponent));
			if (!aed)
				continue;

			if (!aed.IsBoundToActivePatient())
			{
				if (!firstFree)
					firstFree = aed;
				continue;
			}

			if (patientId.IsValid() && aed.GetBoundPatientId() == patientId)
				return aed;
		}

		return firstFree;
	}

	static bool HasAvailableAEDInInventory(IEntity user, RplId patientId)
	{
		return FindAvailableAEDInInventory(user, patientId) != null;
	}

	static int CountAvailableAEDInInventory(IEntity user, RplId patientId)
	{
		if (!user)
			return 0;

		SCR_InventoryStorageManagerComponent invMgr = SCR_InventoryStorageManagerComponent.Cast(user.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!invMgr)
			return 0;

		array<IEntity> matches = {};
		invMgr.FindItems(matches, new MED82_AEDItemPredicate());

		int count = 0;
		foreach (IEntity item : matches)
		{
			if (!item || item.IsDeleted())
				continue;

			MED82_AEDComponent aed = MED82_AEDComponent.Cast(item.FindComponent(MED82_AEDComponent));
			if (aed && aed.IsAvailableForPatient(patientId))
				count++;
		}

		return count;
	}
}

sealed class MED82_AEDItemPredicate : InventorySearchPredicate
{
	void MED82_AEDItemPredicate()
	{
		QueryComponentTypes.Insert(MED82_AEDComponent);
	}
}
