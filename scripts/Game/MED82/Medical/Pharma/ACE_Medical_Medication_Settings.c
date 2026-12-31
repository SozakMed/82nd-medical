// 82nd Medical (MED82_Medical) - derived from / extending ACE Anvil
// Copyright (C) 2024 acemod
// Copyright (C) 2026 82nd Medical mod authors
// Modified by the 82nd Medical mod authors, 2026: Modifies ACE_Medical_Medication_Settings to register pharmacokinetics and pharmacodynamics for MED82 drugs.
// Licensed under the GNU General Public License v2.0 or later (see LICENSE).

[BaseContainerProps()]
modded class ACE_Medical_Medication_Settings : ACE_ModSettings
{
	override void Init()
	{
		super.Init();

		if (!m_aPharmacokineticsConfigs)
			m_aPharmacokineticsConfigs = {};

		if (!m_aPharmacodynamicsConfigs)
			m_aPharmacodynamicsConfigs = {};

		MED82_RegisterPKConfigs();
		MED82_RegisterPDConfigs();
	}

	protected void MED82_EnsurePKConfig(ACE_Medical_EDrugType drugType, float activationRate, float deactivationRate)
	{
		if (GetPharmacokineticsConfig(drugType))
			return;

		ACE_Medical_PharmacokineticsConfig cfg = new ACE_Medical_PharmacokineticsConfig();
		cfg.m_eType = drugType;
		cfg.m_fActivationRateConstant = activationRate;
		cfg.m_fDeactivationRateConstant = deactivationRate;
		m_aPharmacokineticsConfigs.Insert(cfg);
	}

	protected void MED82_RegisterPKConfigs()
	{
		MED82_EnsurePKConfig(ACE_Medical_EDrugType.MED82_TXA, 0.025, 0.0012);
		MED82_EnsurePKConfig(ACE_Medical_EDrugType.MED82_FENTANYL, 0.06180246, 0.0018);
		MED82_EnsurePKConfig(ACE_Medical_EDrugType.MED82_AMIODARONE, 0.030, 0.0008);
		MED82_EnsurePKConfig(ACE_Medical_EDrugType.MED82_LIDOCAINE, 0.050, 0.0028);
		MED82_EnsurePKConfig(ACE_Medical_EDrugType.MED82_ONDANSETRON, 0.050, 0.0010);
		MED82_EnsurePKConfig(ACE_Medical_EDrugType.MED82_NOREPINEPHRINE, 0.080, 0.0150);
	}

	protected ACE_Medical_PharmacodynamicsConfig MED82_MakePD(
		ACE_Medical_EDrugType drugType,
		float ec50,
		float gamma = 1.0,
		bool antagonizedByNaloxone = false)
	{
		ACE_Medical_PharmacodynamicsConfig pd = new ACE_Medical_PharmacodynamicsConfig();
		pd.m_eType = drugType;
		pd.m_fEC50 = ec50;
		pd.m_fGamma = gamma;

		if (antagonizedByNaloxone)
		{
			ACE_Medical_PharmacodynamicsConfig naloxone = new ACE_Medical_PharmacodynamicsConfig();
			naloxone.m_eType = ACE_Medical_EDrugType.NALOXONE;
			naloxone.m_fEC50 = 120.0;
			naloxone.m_fGamma = 1.0;
			pd.m_aAntagonistConfigs = { naloxone };
		}

		return pd;
	}

	protected bool MED82_HasDrugInEffect(ACE_Medical_DrugEffectConfig effect, ACE_Medical_EDrugType drugType)
	{
		if (!effect || !effect.m_aDrugConfigs)
			return false;

		foreach (ACE_Medical_PharmacodynamicsConfig pd : effect.m_aDrugConfigs)
		{
			if (pd && pd.m_eType == drugType)
				return true;
		}

		return false;
	}

	protected void MED82_RemoveDrugFromEffect(ACE_Medical_DrugEffectConfig effect, ACE_Medical_EDrugType drugType)
	{
		if (!effect || !effect.m_aDrugConfigs)
			return;

		for (int i = effect.m_aDrugConfigs.Count() - 1; i >= 0; i--)
		{
			ACE_Medical_PharmacodynamicsConfig pd = effect.m_aDrugConfigs[i];
			if (pd && pd.m_eType == drugType)
				effect.m_aDrugConfigs.RemoveOrdered(i);
		}
	}

	protected void MED82_RegisterPDConfigs()
	{
		bool hasClottingEffect = false;
		float txaMaxBoost = MED82_Settings.m_fTXAMaxClottingBoost;

		foreach (ACE_Medical_DrugEffectConfig effect : m_aPharmacodynamicsConfigs)
		{
			if (!effect)
				continue;

			if (!effect.m_aDrugConfigs)
				effect.m_aDrugConfigs = {};

			if (MED82_ClottingDrugEffect.Cast(effect))
			{
				hasClottingEffect = true;
				MED82_ClottingDrugEffect.Cast(effect).SetMaxEffect(txaMaxBoost);
				if (!MED82_HasDrugInEffect(effect, ACE_Medical_EDrugType.MED82_TXA))
					effect.m_aDrugConfigs.Insert(MED82_MakePD(ACE_Medical_EDrugType.MED82_TXA, 120.0, 1.8));
			}
			else if (ACE_Medical_PainSuppressionDrugEffect.Cast(effect))
			{
				if (!MED82_HasDrugInEffect(effect, ACE_Medical_EDrugType.MED82_FENTANYL))
					effect.m_aDrugConfigs.Insert(MED82_MakePD(ACE_Medical_EDrugType.MED82_FENTANYL, 100.321, 2.7, true));
			}
			else if (ACE_Medical_HeartRateEffect.Cast(effect))
			{
				if (!MED82_HasDrugInEffect(effect, ACE_Medical_EDrugType.MED82_FENTANYL))
					effect.m_aDrugConfigs.Insert(MED82_MakePD(ACE_Medical_EDrugType.MED82_FENTANYL, -35.0, 1.0, true));
			}
			else if (ACE_Medical_SystemicVascularResistencDrugEffect.Cast(effect))
			{
				MED82_RemoveDrugFromEffect(effect, ACE_Medical_EDrugType.PHENYLEPHRINE);
			}
		}

		if (!hasClottingEffect)
		{
			MED82_ClottingDrugEffect clotting = new MED82_ClottingDrugEffect();
			clotting.SetMaxEffect(txaMaxBoost);
			clotting.m_aDrugConfigs = { MED82_MakePD(ACE_Medical_EDrugType.MED82_TXA, 120.0, 1.8, false) };
			m_aPharmacodynamicsConfigs.Insert(clotting);
		}
	}
}
