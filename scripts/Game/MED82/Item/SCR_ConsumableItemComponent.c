// 82nd Medical (MED82_Medical)
// Copyright (C) 2026 82nd Medical mod authors
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

modded class SCR_ConsumableItemComponent : SCR_GadgetComponent
{
	protected bool m_bMED82_MenuManaged = false;

	void MED82_SetMenuManaged(bool managed)
	{
		m_bMED82_MenuManaged = managed;
	}

	bool MED82_IsMenuManaged()
	{
		return m_bMED82_MenuManaged;
	}

	void MED82_SpawnLitterIfEnabled(IEntity patient)
	{
		if (!Replication.IsServer())
			return;

		ACE_Medical_Core_Settings settings = ACE_SettingsHelperT<ACE_Medical_Core_Settings>.GetModSettings();
		if (settings && !settings.m_bLitterEnabled)
			return;

		SCR_ConsumableItemComponentClass data = SCR_ConsumableItemComponentClass.Cast(GetComponentData(GetOwner()));
		if (!data || !data.ACE_Medical_ShouldSpawnLitterOnItemUseComplete())
			return;

		ChimeraCharacter patientChar = ChimeraCharacter.Cast(patient);
		if (!patientChar)
			patientChar = m_CharacterOwner;

		if (!patientChar || patientChar.IsInVehicle())
			return;

		ACE_Medical_SpawnLitter(patientChar.GetOrigin());
	}

	override protected void OnApplyToCharacter(IEntity item, bool successful, ItemUseParameters animParams)
	{
		if (m_bMED82_MenuManaged && item == GetOwner())
		{
			m_bMED82_MenuManaged = false;

			int healedGroup = -1;
			if (animParams)
				healedGroup = animParams.GetIntParam();

			ClearInvokers(healedGroup);

			if (!successful && item && !item.IsDeleted() && m_bAlternativeModelOnAction)
				SetAlternativeModel(false);

			return;
		}

		super.OnApplyToCharacter(item, successful, animParams);
	}
}
