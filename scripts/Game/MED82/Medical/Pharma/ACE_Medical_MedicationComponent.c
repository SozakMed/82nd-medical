// 82nd Medical (MED82_Medical) - derived from / extending ACE Anvil
// Copyright (C) 2024 acemod
// Copyright (C) 2026 82nd Medical mod authors
// Modified by the 82nd Medical mod authors, 2026: Modifies ACE_Medical_MedicationComponent to add opioid reversal dose removal and MED82 drug interactions.
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

modded class ACE_Medical_MedicationComponent : ScriptComponent
{
	override void AddMedication(ACE_Medical_Dose dose)
	{
		super.AddMedication(dose);

		if (!Replication.IsServer() || !dose)
			return;

		IEntity owner = GetOwner();
		if (!owner)
			return;

		ACE_Medical_EDrugType drugType = dose.GetDrugType();
		MED82_CardiacComponent cardiacComp = MED82_CardiacComponent.Cast(owner.FindComponent(MED82_CardiacComponent));
		ACE_Medical_VitalsComponent vitals = ACE_Medical_VitalsComponent.Cast(owner.FindComponent(ACE_Medical_VitalsComponent));

		switch (drugType)
		{
			case ACE_Medical_EDrugType.EPINEPHRINE:
			{
				if (cardiacComp)
					cardiacComp.OnEpinephrineAdministered();
				break;
			}

			case ACE_Medical_EDrugType.MED82_AMIODARONE:
			{
				if (cardiacComp)
					cardiacComp.OnAmiodaroneAdministered();
				break;
			}

			case ACE_Medical_EDrugType.MED82_LIDOCAINE:
			{
				if (cardiacComp)
					cardiacComp.OnLidocaineAdministered();
				break;
			}

			case ACE_Medical_EDrugType.PHENYLEPHRINE:
			{
				if (vitals)
					vitals.MED82_OnPhenylephrineAdministered(120.0);
				break;
			}

			case ACE_Medical_EDrugType.MED82_NOREPINEPHRINE:
			{
				if (vitals)
					vitals.MED82_OnNorepinephrineAdministered(120.0);
				break;
			}

			case ACE_Medical_EDrugType.MED82_ONDANSETRON:
			{
				if (vitals)
					vitals.MED82_OnOndansetronAdministered(600.0);
				break;
			}
		}
	}

	bool MED82_RemoveOneOpioidDose()
	{
		if (!Replication.IsServer())
			return false;

		if (MED82_RemoveSingleDoseOfDrug(ACE_Medical_EDrugType.MORPHINE))
			return true;

		if (MED82_RemoveSingleDoseOfDrug(ACE_Medical_EDrugType.MED82_FENTANYL))
			return true;

		return false;
	}

	protected bool MED82_RemoveSingleDoseOfDrug(ACE_Medical_EDrugType targetDrug)
	{
		int idx = m_aDrugs.Find(targetDrug);
		if (idx < 0 || idx >= m_aDoses.Count())
			return false;

		array<ref ACE_Medical_Dose> doseList = m_aDoses[idx];
		if (!doseList || doseList.IsEmpty())
		{
			m_aDrugs.RemoveOrdered(idx);
			m_aDoses.RemoveOrdered(idx);
			return false;
		}

		doseList.RemoveOrdered(0);

		if (doseList.IsEmpty())
		{
			m_aDrugs.RemoveOrdered(idx);
			m_aDoses.RemoveOrdered(idx);
		}

		if (m_aDrugs.IsEmpty())
		{
			ACE_Medical_Medication_Settings settings = ACE_SettingsHelperT<ACE_Medical_Medication_Settings>.GetModSettings();
			SCR_ChimeraCharacter ownerChar = SCR_ChimeraCharacter.Cast(GetOwner());
			if (settings && settings.m_aPharmacodynamicsConfigs && ownerChar)
			{
				ACE_Medical_CharacterContext ctx = new ACE_Medical_CharacterContext(ownerChar);
				foreach (ACE_Medical_DrugEffectConfig effect : settings.m_aPharmacodynamicsConfigs)
				{
					if (ACE_Medical_PainSuppressionDrugEffect.Cast(effect))
						effect.ClearEffect(ctx);
				}
			}
		}

		return true;
	}

	override void Clear()
	{
		super.Clear();

		IEntity owner = GetOwner();
		if (!owner)
			return;

		ACE_Medical_VitalsComponent vitals = ACE_Medical_VitalsComponent.Cast(owner.FindComponent(ACE_Medical_VitalsComponent));
		if (vitals)
			vitals.MED82_ClearPharmaStates();
	}
}
